#include <QMatrix4x4>
#include <QQuaternion>
#include <QVariantMap>
#include <QColor>
#include <QFile>
#include <QQuick3DGeometry>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QUrl>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <QRegularExpression>
#include <memory>
#include <array>
#include <functional>
#include <assimp/Importer.hpp>
#include <assimp/Exporter.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/GltfMaterial.h>

QString convertModel(const QString &source,const QString &target,bool motionOnly){
    Assimp::Importer loader;
    auto scene=loader.ReadFile(QFile::encodeName(source).constData(),
        aiProcess_Triangulate|(motionOnly?0:aiProcess_EmbedTextures));
    if(scene&&motionOnly){
        // Las pistas faciales del FBX pueden durar más que la toma corporal.
        // El importador de clips sólo utiliza los canales de los huesos.
        for(unsigned i=0;i<scene->mNumAnimations;i++){
            auto a=scene->mAnimations[i];
            for(unsigned j=0;j<a->mNumMorphMeshChannels;j++)delete a->mMorphMeshChannels[j];
            delete[] a->mMorphMeshChannels;
            a->mMorphMeshChannels=nullptr;a->mNumMorphMeshChannels=0;
        }
    }
    if(scene)scene=loader.ApplyPostProcessing(aiProcess_ValidateDataStructure);
    if(!scene)return QString::fromUtf8(loader.GetErrorString());
    Assimp::Exporter exporter;
    if(exporter.Export(scene,"glb2",QFile::encodeName(target).constData())!=AI_SUCCESS)
        return QString::fromUtf8(exporter.GetErrorString());
    return {};
}

using Point=QVector3D;
using Triangle=std::function<void(Point,Point,Point,QColor)>;

namespace {
struct Piece {
    QVariantMap fields;
    QVector<Point> points;
    QVector<quint32> indices;
    std::unique_ptr<QQuick3DGeometry> mesh;
};
struct ModelData {
    QTemporaryDir images;
    std::vector<Piece> pieces;
    qint64 modified=0;
};
QHash<QString,std::shared_ptr<ModelData>> cache;
ModelData &readParts(const QString &path){
    auto &entry=cache[path];
    auto modified=QFileInfo(path).lastModified().toMSecsSinceEpoch();
    if(entry&&entry->modified==modified)return *entry;
    entry=std::make_shared<ModelData>();
    auto &out=*entry;
    out.modified=modified;
    if(path.startsWith(":/forms/")){
        static const auto forms=[]{
            QFile file(":/forms.bin");if(!file.open(QIODevice::ReadOnly))return QJsonObject{};
            return QJsonDocument::fromJson(file.readAll()).object();
        }();
        auto buffers=forms[path.section('/',-1)].toArray();
        if(buffers.size()!=2)return out;
        auto &piece=out.pieces.emplace_back();
        piece.mesh=std::make_unique<QQuick3DGeometry>();
        auto g=piece.mesh.get();
        QQmlEngine::setObjectOwnership(g,QQmlEngine::CppOwnership);
        auto vertices=QByteArray::fromBase64(buffers[0].toString().toLatin1());
        auto indices=QByteArray::fromBase64(buffers[1].toString().toLatin1());
        for(int i=0;i+32<=vertices.size();i+=32){
            float p[3];memcpy(p,vertices.constData()+i,12);
            piece.points.emplace_back(p[0],p[1],p[2]);
        }
        piece.indices.resize(indices.size()/4);memcpy(piece.indices.data(),indices.constData(),indices.size());
        using A=QQuick3DGeometry::Attribute;
        g->setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
        g->setBounds(Point(-1,-1,-1),Point(1,1,1));g->setStride(32);
        g->addAttribute(A::PositionSemantic,0,A::F32Type);g->addAttribute(A::NormalSemantic,12,A::F32Type);
        g->addAttribute(A::TexCoord0Semantic,24,A::F32Type);g->addAttribute(A::IndexSemantic,0,A::U32Type);
        g->setVertexData(vertices);g->setIndexData(indices);
        piece.fields["geometry"]=QVariant::fromValue(g);
        return out;
    }
    Assimp::Importer loader;
    auto scene=loader.ReadFile(QFile::encodeName(path).constData(),
        aiProcess_Triangulate|aiProcess_GenSmoothNormals|aiProcess_ValidateDataStructure);
    if(!scene)return out;
    std::function<void(aiNode*,aiMatrix4x4)> visit=[&](aiNode* node,aiMatrix4x4 transform){
        transform*=node->mTransformation;
        auto normalMatrix=aiMatrix3x3(transform).Inverse().Transpose();
        for(unsigned j=0;j<node->mNumMeshes;j++){
            auto source=scene->mMeshes[node->mMeshes[j]];
            auto material=scene->mMaterials[source->mMaterialIndex];
            auto &piece=out.pieces.emplace_back();
            Point low(1e30,1e30,1e30),high=-low;
            for(unsigned k=0;k<source->mNumVertices;k++){
                auto p=transform*source->mVertices[k];
                auto &v=piece.points.emplace_back(p.x,p.y,p.z);
                for(int d=0;d<3;d++){low[d]=qMin(low[d],v[d]);high[d]=qMax(high[d],v[d]);}
            }
            auto size=high-low,center=(high+low)*.5;
            for(int d=0;d<3;d++)if(size[d]<1e-7f)size[d]=1;
            QVector<float> vertices;
            vertices.reserve(piece.points.size()*8);
            for(int k=0;k<piece.points.size();k++){
                auto &p=piece.points[k];
                p=(p-center)/size;
                auto n=source->HasNormals()?normalMatrix*source->mNormals[k]:aiVector3D(0,1,0);
                auto uv=source->HasTextureCoords(0)?source->mTextureCoords[0][k]:aiVector3D();
                auto nn=(Point(n.x,n.y,n.z)*size).normalized();
                vertices<<p.x()<<p.y()<<p.z()<<nn.x()<<nn.y()<<nn.z()<<uv.x<<uv.y;
            }
            for(unsigned k=0;k<source->mNumFaces;k++){
                auto &face=source->mFaces[k];
                if(face.mNumIndices==3)for(int v=0;v<3;v++)piece.indices<<face.mIndices[v];
            }
            piece.mesh=std::make_unique<QQuick3DGeometry>();
            auto g=piece.mesh.get();
            QQmlEngine::setObjectOwnership(g,QQmlEngine::CppOwnership);
            using A=QQuick3DGeometry::Attribute;
            g->setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
            g->setBounds(Point(-.5,-.5,-.5),Point(.5,.5,.5));g->setStride(32);
            g->addAttribute(A::PositionSemantic,0,A::F32Type);
            g->addAttribute(A::NormalSemantic,12,A::F32Type);
            g->addAttribute(A::TexCoord0Semantic,24,A::F32Type);
            g->addAttribute(A::IndexSemantic,0,A::U32Type);
            g->setVertexData(QByteArray(reinterpret_cast<const char*>(vertices.constData()),vertices.size()*4));
            g->setIndexData(QByteArray(reinterpret_cast<const char*>(piece.indices.constData()),piece.indices.size()*4));
            aiColor3D diffuse(1,1,1), emission(0,0,0);
            material->Get(AI_MATKEY_COLOR_DIFFUSE,diffuse);
            material->Get(AI_MATKEY_COLOR_EMISSIVE,emission);
            float strength=1;
            material->Get(AI_MATKEY_EMISSIVE_INTENSITY,strength);
            auto &f=piece.fields;
            f={{"geometry",QVariant::fromValue(g)},{"nombre",QString::fromUtf8(node->mName.C_Str())},
               {"ancho",size.x()},{"alto",size.y()},{"fondo",size.z()},{"x",center.x()},{"y",center.y()},{"z",center.z()},
               {"color",QColor::fromRgbF(sqrtf(diffuse.r),sqrtf(diffuse.g),sqrtf(diffuse.b)).name()},
               {"emissive",Point(emission.r,emission.g,emission.b)*strength}};
            float metal=0,rough=.65f,opacity=1,cutoff=.5f,normal=1;
            aiString alpha;
            material->Get(AI_MATKEY_METALLIC_FACTOR,metal);
            material->Get(AI_MATKEY_ROUGHNESS_FACTOR,rough);
            material->Get(AI_MATKEY_OPACITY,opacity);
            material->Get(AI_MATKEY_GLTF_ALPHAMODE,alpha);
            material->Get(AI_MATKEY_GLTF_ALPHACUTOFF,cutoff);
            material->Get(AI_MATKEY_GLTF_TEXTURE_SCALE(aiTextureType_NORMALS,0),normal);
            f["metal"]=metal;f["rough"]=rough;f["opacity"]=opacity;
            f["alphaMode"]=QString::fromUtf8(alpha.C_Str());f["cutoff"]=cutoff;f["normalStrength"]=normal;
            auto textureFor=[&](aiTextureType type,const char *key){
                aiString texture;
                if(material->GetTexture(type,0,&texture)!=AI_SUCCESS)return;
                auto image=scene->GetEmbeddedTexture(texture.C_Str());
                if(image&&image->mHeight==0&&out.images.isValid()){
                    auto file=out.images.filePath(QString::number(quintptr(image))+"."+QString::fromLatin1(image->achFormatHint).remove(QRegularExpression("[^a-zA-Z0-9]")));
                    QFile dst(file);
                    if(image->pcData&&!dst.exists()&&dst.open(QIODevice::WriteOnly))dst.write(reinterpret_cast<const char*>(image->pcData),image->mWidth);
                    if(dst.exists())f[key]=QUrl::fromLocalFile(file);
                }
            };
            textureFor(aiTextureType_DIFFUSE,"texture");
            textureFor(aiTextureType_NORMALS,"normalMap");
            textureFor(aiTextureType_EMISSIVE,"emissionMap");
            textureFor(aiTextureType_METALNESS,"metalMap");
            textureFor(aiTextureType_DIFFUSE_ROUGHNESS,"roughMap");
            textureFor(aiTextureType_LIGHTMAP,"aoMap");
            if(!f.contains("aoMap"))textureFor(aiTextureType_AMBIENT_OCCLUSION,"aoMap");
        }
        for(unsigned k=0;k<node->mNumChildren;k++)visit(node->mChildren[k],transform);
    };
    visit(scene->mRootNode,aiMatrix4x4());
    qInfo()<<"Piezas cargadas:"<<QFileInfo(path).fileName()<<out.pieces.size();
    return out;
}
}
void clearParts(){cache.clear();}
QVariantMap partInfo(const QString &path,int index){
    if(path.isEmpty())return {};
    auto &parts=readParts(path).pieces;
    if(index<0)return {{"count",int(parts.size())}};
    if(size_t(index)>=parts.size())return {};
    return parts[index].fields;
}

// Project coordinates are metres; the Qt viewport uses centimetres.
bool geometry(const QVariantMap &o,const QString &path,const Triangle &emitFace) {
    QMatrix4x4 model;
    model.translate(o["x"].toFloat(),o["y"].toFloat(),o["z"].toFloat());
    auto rot=o["rot"].toList();
    model.rotate(QQuaternion::fromEulerAngles(qRadiansToDegrees(rot.value(0).toFloat()),
      qRadiansToDegrees(rot.value(1).toFloat()),qRadiansToDegrees(rot.value(2).toFloat())));
    model.scale(o.value("ancho",1).toFloat(),o.value("alto",1).toFloat(),o.value("fondo",1).toFloat());
    QColor color(o.value("color","#829adc").toString());
    if(!o["modelo"].toString().isEmpty()){
        if(path.isEmpty())return false;
        int index=o.value("pieza",-1).toInt();
        if(index>=0){
            auto &parts=readParts(path).pieces;
            if(size_t(index)>=parts.size())return false;
            auto &p=parts[index];
            auto point=[&](int i){return model.map(p.points[p.indices[i]]);};
            for(int i=0;i+2<p.indices.size();i+=3)
                emitFace(point(i),point(i+1),point(i+2),QColor(p.fields["color"].toString()));
            return true;
        }
        Assimp::Importer loader;
        auto raw=loader.ReadFile(QFile::encodeName(path).constData(),
            aiProcess_Triangulate|aiProcess_PreTransformVertices|aiProcess_ValidateDataStructure);
        if(!raw)return false;
        bool any=false;
        for(unsigned i=0;i<raw->mNumMeshes;i++){
            auto mesh=raw->mMeshes[i];
            aiColor3D diffuse;
            auto mat=color;
            if(raw->mMaterials[mesh->mMaterialIndex]->Get(AI_MATKEY_COLOR_DIFFUSE,diffuse)==AI_SUCCESS)
                mat=QColor::fromRgbF(diffuse.r,diffuse.g,diffuse.b);
            auto point=[&](unsigned index){
                auto p=mesh->mVertices[index];
                return model.map(Point(p.x,p.y,p.z));
            };
            for(unsigned k=0;k<mesh->mNumFaces;k++){
                auto &face=mesh->mFaces[k];
                if(face.mNumIndices!=3)continue;
                auto t=face.mIndices;
                emitFace(point(t[0]),point(t[1]),point(t[2]),mat);any=true;
            }
        }
        return any;
    }
    auto face=[&](Point a,Point b,Point c){emitFace(model.map(a),model.map(b),model.map(c),color);};
    auto shape=o["forma"].toString();
    if(!shape.isEmpty()&&shape!="caja"&&shape!="esfera"&&shape!="cilindro"&&shape!="cono"){
        auto &forms=readParts(":/forms/"+shape).pieces;
        if(forms.empty())return false;
        auto &f=forms.front();
        for(int i=0;i+2<f.indices.size();i+=3)
            face(f.points[f.indices[i]],f.points[f.indices[i+1]],f.points[f.indices[i+2]]);
        return true;
    }
    if(shape=="esfera"||shape=="cono"||shape=="cilindro"){
        bool sphere=shape=="esfera";
        int rows=sphere?16:1;
        auto point=[&](int i,int j){
            float u=i*float(M_PI)/16,v=(float(j)/rows-.5f)*float(M_PI);
            float r=sphere?.5f*cosf(v):shape=="cono"&&j?0:.5f;
            return Point(r*cosf(u),sphere?.5f*sinf(v):j-.5f,r*sinf(u));
        };
        for(int i=0;i<32;i++)for(int j=0;j<rows;j++){
            auto a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
            if(!sphere||j>0)face(a,c,b);
            if(shape!="cono"&&(!sphere||j<rows-1))face(a,d,c);
            if(!sphere){
                face({0,-.5f,0},a,b);
                if(shape!="cono")face({0,.5f,0},c,d);
            }
        }
    }else{
        Point p[8];
        for(int i=0;i<8;i++)p[i]=Point((i&1)-.5f,((i>>1)&1)-.5f,((i>>2)&1)-.5f);
        const int sides[][4]={{0,2,3,1},{4,5,7,6},{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3}};
        for(auto &s:sides){face(p[s[0]],p[s[1]],p[s[2]]);face(p[s[0]],p[s[2]],p[s[3]]);}
    }
    return true;
}
