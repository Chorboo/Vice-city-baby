#include <QMatrix4x4>
#include <QQuaternion>
#include <QVariantMap>
#include <QColor>
#include <QFile>
#include <memory>
#include <array>
#include <functional>
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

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
        cgltf_options opt{};
        cgltf_data *raw=nullptr;
        if(cgltf_parse_file(&opt,QFile::encodeName(path).constData(),&raw)!=cgltf_result_success)return false;
        std::unique_ptr<cgltf_data,decltype(&cgltf_free)> data(raw,cgltf_free);
        for(size_t i=0;i<raw->buffers_count;i++){
            auto uri=raw->buffers[i].uri;
            if(uri&&strncmp(uri,"data:",5)!=0)return false;
        }
        if(cgltf_load_buffers(&opt,raw,nullptr)!=cgltf_result_success||cgltf_validate(raw)!=cgltf_result_success)return false;
        bool any=false;
        for(size_t i=0;i<raw->nodes_count;i++){
            auto &node=raw->nodes[i];
            if(!node.mesh)continue;
            float m[16];cgltf_node_transform_world(&node,m);
            const auto matrix=model*QMatrix4x4(m).transposed();
            for(size_t j=0;j<node.mesh->primitives_count;j++){
                auto &prim=node.mesh->primitives[j];
                if(prim.type!=cgltf_primitive_type_triangles)continue;
                auto pos=cgltf_find_accessor(&prim,cgltf_attribute_type_position,0);
                if(!pos||pos->is_sparse||(prim.indices&&prim.indices->is_sparse))continue;
                auto mat=color;
                if(prim.material&&prim.material->has_pbr_metallic_roughness){
                    auto c=prim.material->pbr_metallic_roughness.base_color_factor;
                    mat=QColor::fromRgbF(c[0],c[1],c[2]);
                }
                auto count=prim.indices?prim.indices->count:pos->count;
                for(size_t k=0;k+2<count;k+=3){
                    Point points[3];
                    for(int t=0;t<3;t++){
                        float p[3];
                        size_t n=prim.indices?cgltf_accessor_read_index(prim.indices,k+t):k+t;
                        if(n>=pos->count||!cgltf_accessor_read_float(pos,n,p,3))return false;
                        points[t]=matrix.map(Point(p[0],p[1],p[2]));
                    }
                    emitFace(points[0],points[1],points[2],mat);any=true;
                }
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
