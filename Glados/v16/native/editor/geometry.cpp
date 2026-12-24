#include <QMatrix4x4>
#include <QQuaternion>
#include <QVariantMap>
#include <QColor>
#include <QFile>
#include <memory>
#include <array>
#include <functional>
#include <assimp/Importer.hpp>
#include <assimp/Exporter.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

QString convertModel(const QString &source,const QString &target){
    Assimp::Importer loader;
    auto scene=loader.ReadFile(QFile::encodeName(source).constData(),
        aiProcess_Triangulate|aiProcess_EmbedTextures|aiProcess_ValidateDataStructure);
    if(!scene)return QString::fromUtf8(loader.GetErrorString());
    Assimp::Exporter exporter;
    if(exporter.Export(scene,"glb2",QFile::encodeName(target).constData())!=AI_SUCCESS)
        return QString::fromUtf8(exporter.GetErrorString());
    return {};
}

using Point=QVector3D;
using Triangle=std::function<void(Point,Point,Point,QColor)>;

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
