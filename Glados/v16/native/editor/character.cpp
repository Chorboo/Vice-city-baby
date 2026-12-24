// GLB 2.0 autocontenido. Solo se leen los intervalos que usa el nivel de detalle.
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtEndian>
#include "meshoptimizer/meshoptimizer.h"
#include <cmath>
#include <vector>

namespace {
using Obj=QJsonObject;
using Arr=QJsonArray;
constexpr int MB=1024*1024;
void require(bool ok,const char *why="GLB no compatible con la optimización"){
    if(!ok)throw QString::fromUtf8(why);
}
quint32 word(QFile &f){
    auto b=f.read(4);require(b.size()==4);return qFromLittleEndian<quint32>(b.data());
}
Obj header(QFile &f){
    require(f.open(QIODevice::ReadOnly)&&word(f)==0x46546c67&&word(f)==2&&word(f)==f.size());
    auto n=word(f);
    require(n<=32*MB&&word(f)==0x4e4f534a);
    auto root=QJsonDocument::fromJson(f.read(n)).object();
    auto length=word(f);
    require(!root.isEmpty()&&length==f.size()-f.pos()-4&&word(f)==0x004e4942);
    return root;
}
struct Builder {
    QFile file;
    Obj root;
    Arr oldViews,oldAccess,views,access;
    qint64 base,triangles=0,kept=0;
    QByteArray bin;
    QHash<int,int> shared;
    explicit Builder(const QString &path):file(path),root(header(file)),
        oldViews(root["bufferViews"].toArray()),oldAccess(root["accessors"].toArray()),base(file.pos()){}
    QByteArray read(int i){
        const auto v=oldViews.at(i).toObject();
        qint64 offset=v["byteOffset"].toInteger(),len=v["byteLength"].toInteger();
        require(offset>=0&&len>0&&len<=128*MB&&offset<=file.size()-base-len&&file.seek(base+offset));
        auto b=file.read(len);require(b.size()==len);return b;
    }
    int append(const QByteArray &b){
        require(bin.size()+b.size()<384*MB,"La copia excede el presupuesto de memoria");
        views.append(Obj{{"buffer",0},{"byteOffset",bin.size()},{"byteLength",b.size()}});
        bin.append(b);
        while(bin.size()%4)bin.append('\0');
        return views.size()-1;
    }
    static int stride(const Obj &a){
        static const QHash<QString,int> widths={{"SCALAR",1},{"VEC2",2},{"VEC3",3},{"VEC4",4},{"MAT4",16}};
        int c=a["componentType"].toInt();
        int n=widths.value(a["type"].toString())*(c==5126||c==5125?4:c==5122||c==5123?2:c==5120||c==5121?1:0);
        require(n>0);return n;
    }
    QByteArray unpack(int id){
        auto a=oldAccess.at(id).toObject();
        int v=a["bufferView"].toInt(-1),n=a["count"].toInt(),w=stride(a);
        require(v>=0&&!a.contains("sparse")&&n>0&&n<=12000000);
        auto b=read(v);
        int step=oldViews.at(v)["byteStride"].toInt(w),off=a["byteOffset"].toInt();
        require(step>=w&&off>=0&&off+qint64(n-1)*step+w<=b.size());
        if(step==w)return b.sliced(off,n*w);
        QByteArray packed(n*w,Qt::Uninitialized);
        for(int i=0;i<n;++i)memcpy(packed.data()+i*w,b.constData()+off+i*step,w);
        return packed;
    }
    int store(Obj a,const QByteArray &bytes){
        a.remove("byteOffset");a["bufferView"]=append(bytes);a["count"]=bytes.size()/stride(a);
        access.append(a);return access.size()-1;
    }
    int retain(int id){
        if(!shared.contains(id))shared[id]=store(oldAccess.at(id).toObject(),unpack(id));
        return shared.value(id);
    }
    Obj primitive(Obj p){
        auto attrs=p["attributes"].toObject();
        int pos=attrs["POSITION"].toInt(-1),idx=p["indices"].toInt(-1);
        auto pa=oldAccess.at(pos).toObject(),ia=oldAccess.at(idx).toObject();
        require(p["mode"].toInt(4)==4&&pa["type"]=="VEC3"&&pa["componentType"]==5126&&ia["type"]=="SCALAR");
        auto positions=unpack(pos),raw=unpack(idx);
        int n=pa["count"].toInt(),count=ia["count"].toInt(),bytes=stride(ia);
        require(count%3==0&&n<=3000000);
        std::vector<unsigned> indices(count);
        for(int i=0;i<count;i++){
            auto src=raw.constData()+i*bytes;
            unsigned x=bytes==4?qFromLittleEndian<quint32>(src):bytes==2?qFromLittleEndian<quint16>(src):quint8(*src);
            require(x<unsigned(n));indices[i]=x;
        }
        triangles+=count/3;
        const auto *xyz=reinterpret_cast<const float*>(positions.constData());
        for(int i=0;i<n*3;i++)require(std::isfinite(xyz[i]));
        if(count>3000){
            std::vector<unsigned> reduced(count);
            auto size=meshopt_simplify(reduced.data(),indices.data(),count,xyz,n,12,
                std::max(1500,count/30*3),.012f,0,nullptr);
            if(size>=3){reduced.resize(size);indices.swap(reduced);}
        }
        kept+=indices.size()/3;
        std::vector<unsigned> remap(n,~0u),order;
        for(auto &x:indices){
            if(remap[x]==~0u){remap[x]=order.size();order.push_back(x);}
            x=remap[x];
        }
        ia["componentType"]=5125;ia.remove("min");ia.remove("max");
        p["indices"]=store(ia,QByteArray::fromRawData(reinterpret_cast<const char*>(indices.data()),indices.size()*4));
        for(auto key:attrs.keys()){
            int id=attrs[key].toInt(-1);
            Obj a=oldAccess.at(id).toObject();
            require(a["count"]==n);
            auto data=id==pos?positions:unpack(id);
            int w=stride(a);
            QByteArray out(order.size()*w,Qt::Uninitialized);
            for(size_t i=0;i<order.size();i++)memcpy(out.data()+i*w,data.constData()+order[i]*w,w);
            a.remove("min");a.remove("max");
            if(id==pos){
                Arr lo,hi;
                for(int k=0;k<3;k++){
                    float l=xyz[order[0]*3+k],h=l;
                    for(auto x:order){l=std::min(l,xyz[x*3+k]);h=std::max(h,xyz[x*3+k]);}
                    lo.append(l);hi.append(h);
                }
                a["min"]=lo;a["max"]=hi;
            }
            attrs[key]=store(a,out);
        }
        p["attributes"]=attrs;p.remove("targets");return p;
    }
    void images(){
        Arr output;
        for(auto item:root["images"].toArray()){
            auto image=item.toObject();
            auto data=read(image["bufferView"].toInt(-1));
            QBuffer input(&data);input.open(QIODevice::ReadOnly);
            QImageReader reader(&input);
            auto size=reader.size();
            require(size.isValid()&&size.width()<=16384&&size.height()<=16384);
            if(std::max(size.width(),size.height())>1024){
                auto limit=size.scaled(1024,1024,Qt::KeepAspectRatio);
                reader.setScaledSize(limit);
                auto pixels=reader.read();
                require(!pixels.isNull(),"No se pudo reducir una textura");
                QByteArray encoded;QBuffer dst(&encoded);dst.open(QIODevice::WriteOnly);
                bool jpeg=image["mimeType"]=="image/jpeg";
                require(pixels.save(&dst,jpeg?"JPEG":"PNG",jpeg?88:-1));
                data=encoded;
            }
            image["bufferView"]=append(data);output.append(image);
        }
        if(!output.isEmpty())root["images"]=output;
    }
    void build(const QString &dest){
        require(root["buffers"].toArray().size()==1&&!root["buffers"].toArray().first().toObject().contains("uri"));
        for(auto e:root["extensionsUsed"].toArray())
            require(!e.toString().startsWith("EXT_mesh")&&e!="KHR_draco_mesh_compression"&&e!="KHR_animation_pointer");
        for(auto v:root["nodes"].toArray())for(auto w:v.toObject()["weights"].toArray())require(w.toDouble()==0,"Pesos faciales activos");
        Arr animations,skins,meshes;
        for(auto v:root["animations"].toArray()){
            auto anim=v.toObject();
            for(auto c:anim["channels"].toArray())
                require(c.toObject().value("target")["path"]!="weights","Este personaje usa animación facial; se conserva el original");
            Arr samplers;
            for(auto t:anim["samplers"].toArray()){
                auto s=t.toObject();
                for(auto key:{"input","output"})s[key]=retain(s[key].toInt(-1));
                samplers.append(s);
            }
            anim["samplers"]=samplers;animations.append(anim);
        }
        for(auto v:root["skins"].toArray()){
            auto skin=v.toObject();
            if(skin.contains("inverseBindMatrices"))skin["inverseBindMatrices"]=retain(skin["inverseBindMatrices"].toInt(-1));
            skins.append(skin);
        }
        for(auto v:root["meshes"].toArray()){
            auto mesh=v.toObject();
            for(auto w:mesh["weights"].toArray())require(w.toDouble()==0,"Pesos faciales activos");
            mesh.remove("weights");
            auto extra=mesh["extras"].toObject();extra.remove("targetNames");
            if(extra.isEmpty())mesh.remove("extras");else mesh["extras"]=extra;
            Arr list;
            for(auto t:mesh["primitives"].toArray())list.append(primitive(t.toObject()));
            mesh["primitives"]=list;meshes.append(mesh);
        }
        Arr nodes;
        for(auto v:root["nodes"].toArray()){auto node=v.toObject();node.remove("weights");nodes.append(node);}
        root["nodes"]=nodes;
        require(kept>0);
        images();
        root["meshes"]=meshes;root["skins"]=skins;
        if(!animations.isEmpty())root["animations"]=animations;
        root["bufferViews"]=views;root["accessors"]=access;root["buffers"]=Arr{Obj{{"byteLength",bin.size()}}};
        auto info=root["asset"].toObject();info["generator"]="Glados16 LOD1";root["asset"]=info;
        auto json=QJsonDocument(root).toJson(QJsonDocument::Compact);
        while(json.size()%4)json.append(' ');
        QSaveFile out(dest);require(out.open(QIODevice::WriteOnly),"No se pudo abrir la caché");
        auto put=[&](quint32 x){x=qToLittleEndian(x);require(out.write(reinterpret_cast<char*>(&x),4)==4);};
        put(0x46546c67);put(2);put(28+json.size()+bin.size());put(json.size());put(0x4e4f534a);
        require(out.write(json)==json.size());put(bin.size());put(0x004e4942);
        require(out.write(bin)==bin.size()&&out.commit(),"No se pudo guardar la copia ligera");
    }
};
}

bool largeCharacter(const QString &path){
    if(QFileInfo(path).size()<96*MB||!path.endsWith(".glb",Qt::CaseInsensitive))return false;
    try{
        QFile f(path);auto root=header(f);
        return !root["skins"].toArray().isEmpty()&&root.value("asset")["generator"]!="Glados16 LOD1";
    }catch(const QString &){return false;}
}
QString characterCache(const QString &path){
    QFileInfo f(path);
    auto key=path.toUtf8()+'\0'+QByteArray::number(f.size())+':'+QByteArray::number(f.lastModified().toMSecsSinceEpoch());
    auto dir=QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)+"/glados/characters-v1/";
    return dir+QCryptographicHash::hash(key,QCryptographicHash::Sha256).toHex()+".glb";
}
int prepareCharacter(const QString &path){
    try{
        auto dest=characterCache(path);
        require(QDir().mkpath(QFileInfo(dest).absolutePath()));
        Builder b(path);b.build(dest);
        qInfo().noquote()<<b.triangles<<"→"<<b.kept<<"triángulos ·"<<QFileInfo(dest).size()/MB<<"MiB";
        return 0;
    }catch(const QString &why){qWarning().noquote()<<why;return 1;}
}
