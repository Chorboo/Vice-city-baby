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
#include <QSet>
#include <QQuaternion>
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
        require(n>0&&n<=12000000&&qint64(n)*w<=128*MB);
        QByteArray packed;
        if(v>=0){
            auto b=read(v);
            int step=oldViews.at(v)["byteStride"].toInt(w),off=a["byteOffset"].toInt();
            require(step>=w&&off>=0&&off+qint64(n-1)*step+w<=b.size());
            if(step==w)packed=b.sliced(off,n*w);
            else{
                packed.resize(n*w);
                for(int i=0;i<n;++i)memcpy(packed.data()+i*w,b.constData()+off+i*step,w);
            }
        }else packed=QByteArray(n*w,0);
        if(a.contains("sparse")){
            auto sp=a["sparse"].toObject(),ix=sp["indices"].toObject(),val=sp["values"].toObject();
            int count=sp["count"].toInt(),type=ix["componentType"].toInt();
            int bytes=type==5121?1:type==5123?2:type==5125?4:0;
            auto ids=read(ix["bufferView"].toInt(-1)),data=read(val["bufferView"].toInt(-1));
            int start=ix["byteOffset"].toInt(),off=val["byteOffset"].toInt();
            require(count>0&&count<=n&&bytes&&start>=0&&off>=0&&
                    start+qint64(count)*bytes<=ids.size()&&off+qint64(count)*w<=data.size());
            for(int i=0;i<count;i++){
                auto src=ids.constData()+start+i*bytes;
                unsigned x=bytes==4?qFromLittleEndian<quint32>(src):bytes==2?qFromLittleEndian<quint16>(src):quint8(*src);
                require(x<unsigned(n));
                memcpy(packed.data()+x*w,data.constData()+off+i*w,w);
            }
        }
        return packed;
    }
    int store(Obj a,const QByteArray &bytes){
        a.remove("sparse");a.remove("byteOffset");a["bufferView"]=append(bytes);a["count"]=bytes.size()/stride(a);
        access.append(a);return access.size()-1;
    }
    int retain(int id){
        if(!shared.contains(id))shared[id]=store(oldAccess.at(id).toObject(),unpack(id));
        return shared.value(id);
    }
    Obj primitive(Obj p,const QList<int> &shapes){
        auto attrs=p["attributes"].toObject();
        int pos=attrs["POSITION"].toInt(-1),idx=p["indices"].toInt(-1);
        auto pa=oldAccess.at(pos).toObject(),ia=oldAccess.at(idx).toObject();
        require(p.value("mode").toInt(4)==4&&pa["type"]=="VEC3"&&pa["componentType"]==5126&&ia["type"]=="SCALAR");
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
        p["attributes"]=attrs;
        Arr targets;
        for(int shape:shapes){
            int id=p["targets"].toArray().at(shape)["POSITION"].toInt(-1);
            auto a=oldAccess.at(id).toObject();
            require(a["count"]==n&&a["type"]=="VEC3"&&a["componentType"]==5126);
            auto data=unpack(id);
            QByteArray out(order.size()*12,Qt::Uninitialized);
            float lo[3]={},hi[3]={};
            for(size_t i=0;i<order.size();i++){
                float delta[3];memcpy(delta,data.constData()+order[i]*12,12);
                memcpy(out.data()+i*12,delta,12);
                for(int k=0;k<3;k++){
                    lo[k]=i?std::min(lo[k],delta[k]):delta[k];
                    hi[k]=i?std::max(hi[k],delta[k]):delta[k];
                }
            }
            a["min"]=Arr{lo[0],lo[1],lo[2]};a["max"]=Arr{hi[0],hi[1],hi[2]};
            targets.append(Obj{{"POSITION",store(a,out)}});
        }
        if(targets.isEmpty())p.remove("targets");else p["targets"]=targets;
        return p;
    }
    void images(){
        Arr output;
        for(auto item:root.value("images").toArray()){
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
    // Blender puede exportar un segundo esqueleto con mallas de referencia.
    // Sólo fusionar el sufijo si toda la jerarquía tiene un equivalente y
    // el modelo principal sólo contiene una pose de reposo.
    bool bindMotion(){
        auto nodes=root["nodes"].toArray(),skins=root["skins"].toArray(),meshes=root["meshes"].toArray();
        auto scenes=root.value("scenes").toArray(),clips=root.value("animations").toArray();
        if(scenes.size()!=1||skins.size()!=2||clips.size()!=2)return false;
        auto scene=scenes.first().toObject();auto roots=scene["nodes"].toArray();
        if(roots.size()!=2||clips.at(0)["name"]!="Default")return false;
        int mainRoot=roots[0].toInt(-1),proxy=roots[1].toInt(-1);
        if(mainRoot<0||proxy!=nodes.size()-1||mainRoot>=proxy)return false;
        const auto suffix=QStringLiteral(".001");
        if(nodes.at(proxy)["name"]!=nodes.at(mainRoot)["name"].toString()+suffix)return false;
        for(auto k:{"scale","translation","rotation","matrix"})if(nodes.at(mainRoot)[k]!=nodes.at(proxy)[k])return false;
        auto joints=skins.at(0)["joints"].toArray(),other=skins.at(1)["joints"].toArray();
        if(joints.isEmpty()||joints.size()!=other.size())return false;
        QHash<int,int> map{{proxy,mainRoot}};
        for(int i=0;i<joints.size();i++){
            int a=joints[i].toInt(-1),b=other[i].toInt(-1);
            if(a<0||a>=mainRoot||b<=mainRoot||b>=proxy||nodes.at(a)["name"]!=nodes.at(b)["name"])return false;
            map[b]=a;
        }
        int firstMesh=meshes.size();
        for(int i=mainRoot+1;i<proxy;i++){
            if(map.contains(i))continue;
            int m=nodes.at(i)["mesh"].toInt(-1);
            if(m<0||m>=meshes.size()||nodes.at(i)["skin"]!=1)return false;
            firstMesh=std::min(firstMesh,m);
            for(int j=0;j<mainRoot;j++){
                int dest=nodes.at(j)["mesh"].toInt(-1);
                if(dest<0||nodes.at(j)["skin"]!=0||nodes.at(i)["name"]!=nodes.at(j)["name"].toString()+suffix)continue;
                if(meshes.at(m)["extras"]["targetNames"]!=meshes.at(dest)["extras"]["targetNames"])return false;
                map[i]=j;break;
            }
            if(!map.contains(i))return false;
        }
        if(firstMesh==meshes.size())return false;
        for(int i=0;i<=mainRoot;i++){
            if(nodes.at(i)["mesh"].toInt(-1)>=firstMesh||nodes.at(i)["skin"]==1)return false;
            for(auto child:nodes.at(i)["children"].toArray())if(child.toInt()>mainRoot)return false;
        }
        for(auto j:other){
            Arr children;
            for(auto c:nodes.at(j.toInt())["children"].toArray())children.append(map.value(c.toInt(),-1));
            if(children!=nodes.at(map.value(j.toInt()))["children"].toArray())return false;
        }
        for(QJsonValue s:clips.at(0)["samplers"].toArray())if(oldAccess.at(s["input"].toInt(-1))["count"].toInt()>2)return false;
        auto motion=clips.at(1).toObject();Arr channels;
        for(auto c:motion["channels"].toArray()){
            auto channel=c.toObject(),target=channel["target"].toObject();
            int dest=map.value(target["node"].toInt(-1),-1);if(dest<0)return false;
            target["node"]=dest;channel["target"]=target;channels.append(channel);
        }
        motion["channels"]=channels;scene["nodes"]=Arr{mainRoot};
        while(nodes.size()>mainRoot+1)nodes.removeLast();
        while(meshes.size()>firstMesh)meshes.removeLast();
        root["nodes"]=nodes;root["meshes"]=meshes;root["scenes"]=Arr{scene};
        root["skins"]=Arr{skins.first()};root["animations"]=Arr{motion};
        return true;
    }
    using Shapes=QHash<int,QList<int>>;
    Shapes facialShapes(){
        auto meshes=root["meshes"].toArray(),nodes=root["nodes"].toArray();
        QHash<int,QVector<float>> scores;
        for(int m=0;m<meshes.size();m++){
            auto prim=meshes.at(m)["primitives"].toArray();require(!prim.isEmpty());
            int count=prim.at(0)["targets"].toArray().size();
            if(count)scores[m].resize(count);
        }
        auto initial=[&](int mesh,Arr weights){
            if(weights.isEmpty())return;
            auto &score=scores[mesh];require(score.size()==weights.size());
            for(int i=0;i<score.size();i++)if(weights[i].toDouble()!=0)score[i]=1e6f;
        };
        for(int m:scores.keys())initial(m,meshes.at(m)["weights"].toArray());
        for(QJsonValue node:nodes)initial(node["mesh"].toInt(-1),node["weights"].toArray());
        for(QJsonValue clip:root.value("animations").toArray())for(QJsonValue channel:clip["channels"].toArray()){
            auto target=channel["target"].toObject();if(target["path"]!="weights")continue;
            int mesh=nodes.at(target["node"].toInt(-1))["mesh"].toInt(-1);
            auto &score=scores[mesh];require(!score.empty());
            auto sampler=clip["samplers"].toArray().at(channel["sampler"].toInt(-1));
            int id=sampler["output"].toInt(-1);
            require(oldAccess.at(id)["componentType"]==5126&&oldAccess.at(id)["type"]=="SCALAR");
            auto data=unpack(id);require(data.size()%(4*score.size())==0);
            auto values=reinterpret_cast<const float*>(data.constData());
            for(int i=0;i<data.size()/4;i++){
                auto &peak=score[i%score.size()];peak=std::max(peak,std::abs(values[i]));
            }
        }
        Shapes selected;
        for(int m:scores.keys()){
            const auto &score=scores[m];auto &ids=selected[m];
            for(int i=0;i<score.size();i++)if(score[i]>0)ids.append(i);
            std::stable_sort(ids.begin(),ids.end(),[&](int a,int b){return score[a]>score[b];});
            // Reservar parte del presupuesto para la boca si la mirada
            // concentra los picos de peso más altos.
            if(ids.size()>8){
                auto names=meshes.at(m)["extras"]["targetNames"].toArray();
                QList<int> chosen;
                for(int id:ids){
                    const auto name=names.at(id).toString();
                    if(score[id]>=1e6f||name.startsWith("Eye_Blink"))chosen.append(id);
                    if(chosen.size()==8)break;
                }
                for(int id:ids){
                    if(chosen.size()>=6)break;
                    if(names.at(id).toString().startsWith("Mouth_")&&!chosen.contains(id))chosen.append(id);
                }
                for(int id:ids){
                    if(chosen.size()==8)break;
                    if(!chosen.contains(id))chosen.append(id);
                }
                ids=chosen;
            }
            std::sort(ids.begin(),ids.end());
        }
        return selected;
    }
    static Arr subset(Arr values,const QList<int> &ids){
        Arr out;for(int id:ids)out.append(values.at(id));return out;
    }
    void clips(const Shapes &selected){
        auto nodes=root["nodes"].toArray(),meshes=root["meshes"].toArray();Arr animations;
        for(auto v:root.value("animations").toArray()){
            auto anim=v.toObject();Arr samplers,channels;
            for(auto c:anim["channels"].toArray()){
                auto channel=c.toObject(),target=channel["target"].toObject();
                auto s=anim["samplers"].toArray().at(channel["sampler"].toInt(-1)).toObject();
                int output=s["output"].toInt(-1);
                if(target["path"]=="weights"){
                    int m=nodes.at(target["node"].toInt(-1))["mesh"].toInt(-1);
                    auto ids=selected.value(m);if(ids.isEmpty())continue;
                    int width=meshes.at(m)["primitives"].toArray().at(0)["targets"].toArray().size();
                    auto src=unpack(output);QByteArray data;
                    for(int i=0;i<src.size();i+=4*width)for(int id:ids)data.append(src.constData()+i+4*id,4);
                    auto a=oldAccess.at(output).toObject();a.remove("min");a.remove("max");
                    s["output"]=store(a,data);
                }else s["output"]=retain(output);
                s["input"]=retain(s["input"].toInt(-1));channel["sampler"]=samplers.size();
                samplers.append(s);channels.append(channel);
            }
            if(channels.isEmpty())continue;
            anim["samplers"]=samplers;anim["channels"]=channels;animations.append(anim);
        }
        if(animations.isEmpty())root.remove("animations");else root["animations"]=animations;
    }
    void build(const QString &dest){
        require(root["buffers"].toArray().size()==1&&!root["buffers"].toArray().first().toObject().contains("uri"));
        for(auto e:root.value("extensionsUsed").toArray())
            require(!e.toString().startsWith("EXT_mesh")&&e!="KHR_draco_mesh_compression"&&e!="KHR_animation_pointer");
        bool linked=bindMotion();
        auto selected=facialShapes();clips(selected);
        Arr skins,meshes;
        for(auto v:root["skins"].toArray()){
            auto skin=v.toObject();
            if(skin.contains("inverseBindMatrices"))skin["inverseBindMatrices"]=retain(skin["inverseBindMatrices"].toInt(-1));
            skins.append(skin);
        }
        for(auto v:root["meshes"].toArray()){
            auto mesh=v.toObject();
            auto ids=selected.value(meshes.size());
            if(ids.empty())mesh.remove("weights");
            else if(mesh.contains("weights"))mesh["weights"]=subset(mesh["weights"].toArray(),ids);
            auto extra=mesh["extras"].toObject();
            if(ids.empty())extra.remove("targetNames");
            else if(extra.contains("targetNames"))extra["targetNames"]=subset(extra["targetNames"].toArray(),ids);
            if(extra.isEmpty())mesh.remove("extras");else mesh["extras"]=extra;
            Arr list;
            for(auto t:mesh["primitives"].toArray())list.append(primitive(t.toObject(),ids));
            mesh["primitives"]=list;meshes.append(mesh);
        }
        Arr nodes;
        for(auto v:root["nodes"].toArray()){
            auto node=v.toObject();auto ids=selected.value(node.value("mesh").toInt(-1));
            if(ids.empty())node.remove("weights");
            else if(node.contains("weights"))node["weights"]=subset(node["weights"].toArray(),ids);
            nodes.append(node);
        }
        if(linked)qInfo()<<"Movimiento vinculado al personaje";
        root["nodes"]=nodes;
        require(kept>0);
        images();
        root["meshes"]=meshes;root["skins"]=skins;
        root["bufferViews"]=views;root["accessors"]=access;root["buffers"]=Arr{Obj{{"byteLength",bin.size()}}};
        auto info=root["asset"].toObject();info["generator"]="Glados16 LOD1";root["asset"]=info;
        save(dest);
    }
    void save(const QString &dest){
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

// Añadir sólo las curvas de huesos compatibles. La nueva copia es autónoma:
// no necesita el FBX, sus texturas ni una segunda instancia del personaje.
QString appendMotions(const QString &model,const QString &motion,const QString &destination,const QString &label){
    try{
        Builder target(model),source(motion);
        auto &root=target.root;
        require(target.file.size()-target.base<384*MB,"Espera a que termine la optimización del personaje");
        require(root.value("buffers").toArray().size()==1&&!root.value("buffers").toArray().at(0).toObject().contains("uri"));
        QHash<QString,int> bones;
        QSet<int> roots;
        const auto nodes=root.value("nodes").toArray(),src=source.root.value("nodes").toArray();
        for(auto skin:root.value("skins").toArray())for(auto j:skin.toObject().value("joints").toArray()){
            int id=j.toInt(-1);
            auto name=nodes.at(id)["name"].toString();
            if(name.isEmpty())continue;
            if(bones.contains(name)&&bones[name]!=id)bones[name]=-1;
            else bones[name]=id;
            roots.insert(id);
        }
        for(int id:bones)for(auto child:nodes.at(id)["children"].toArray())roots.remove(child.toInt());
        require(!bones.isEmpty(),"El modelo seleccionado no tiene esqueleto");
        source.bindMotion();
        target.views=target.oldViews;target.access=target.oldAccess;
        target.bin=target.file.readAll();
        while(target.bin.size()%4)target.bin.append('\0');
        QHash<int,int> copied;
        auto copy=[&](int id){
            if(!copied.contains(id)){
                auto a=source.oldAccess.at(id).toObject();
                require(a["componentType"]==5126,"Curva de animación no compatible");
                copied[id]=target.store(a,source.unpack(id));
            }
            return copied.value(id);
        };
        auto animations=root.value("animations").toArray();
        auto initial=animations.size();
        for(auto value:source.root.value("animations").toArray()){
            auto clip=value.toObject();
            Arr channels,samplers;
            QSet<QString> used;
            for(auto v:clip.value("channels").toArray()){
                auto ch=v.toObject(),t=ch["target"].toObject();
                auto path=t["path"].toString();
                if(path!="translation"&&path!="rotation"&&path!="scale")continue;
                auto name=src.at(t["node"].toInt(-1))["name"].toString();
                int id=bones.value(name,-1);
                if(id<0||used.contains(name+":"+path))continue;
                used.insert(name+":"+path);
                auto sampler=clip.value("samplers").toArray().at(ch["sampler"].toInt(-1)).toObject();
                sampler["input"]=copy(sampler.value("input").toInt(-1));
                int output=sampler.value("output").toInt(-1);
                // Blender y FBX pueden usar ejes verticales distintos en la raíz.
                // Convertir sólo el espacio de la raíz, sin girar los hijos.
                auto orientation=[](QJsonValue node){
                    const auto q=node["rotation"].toArray();
                    return QQuaternion(q.at(3).toDouble(1),q.at(0).toDouble(),q.at(1).toDouble(),q.at(2).toDouble()).normalized();
                };
                QQuaternion basis;
                if(roots.contains(id)&&path!="scale")
                    basis=orientation(nodes.at(id))*orientation(src.at(t["node"].toInt())).conjugated();
                if(std::abs(basis.scalar())>.999999f)sampler["output"]=copy(output);
                else{
                    auto a=source.oldAccess.at(output).toObject();
                    const bool rotation=path=="rotation";
                    require(a["componentType"]==5126&&a["type"]==(rotation?"VEC4":"VEC3"));
                    auto data=source.unpack(output);
                    for(int i=0;i<data.size();i+=rotation?16:12){
                        float v[4];memcpy(v,data.constData()+i,rotation?16:12);
                        if(rotation){
                            auto q=basis*QQuaternion(v[3],v[0],v[1],v[2]);
                            v[0]=q.x();v[1]=q.y();v[2]=q.z();v[3]=q.scalar();
                        }else{
                            auto p=basis.rotatedVector({v[0],v[1],v[2]});
                            v[0]=p.x();v[1]=p.y();v[2]=p.z();
                        }
                        memcpy(data.data()+i,v,rotation?16:12);
                    }
                    a.remove("min");a.remove("max");
                    sampler["output"]=target.store(a,data);
                }
                t["node"]=id;ch["target"]=t;ch["sampler"]=samplers.size();
                channels.append(ch);samplers.append(sampler);
            }
            if(channels.isEmpty())continue;
            auto name=clip.value("name").toString();
            if(name.isEmpty()||name=="Default")name=label;
            for(QJsonValue existing:animations)if(existing["name"]==name){
                name=label+" · "+name+" #"+QString::number(animations.size()+1);break;
            }
            animations.append(Obj{{"name",name},{"channels",channels},{"samplers",samplers}});
        }
        require(animations.size()>initial,"Sin pistas compatibles. Usa animaciones con los mismos nombres de huesos.");
        root["animations"]=animations;root["accessors"]=target.access;root["bufferViews"]=target.views;
        root["buffers"]=Arr{Obj{{"byteLength",target.bin.size()}}};
        target.save(destination);
        return {};
    }catch(const QString &why){return why;}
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
    auto dir=QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)+"/glados/characters-v2/";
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
