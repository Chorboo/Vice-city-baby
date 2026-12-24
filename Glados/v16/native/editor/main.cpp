#include <QApplication>
#include <QFileDialog>
#include <QColorDialog>
#include <QSettings>
#include <QMessageBox>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QProcess>
#include <QTimer>
#include <QThread>
#include <QUuid>
#include <QMatrix4x4>
#include <QQuick3DGeometry>
#include <QDesktopServices>
#include <QDirIterator>
#include <QInputDialog>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <vulkan/vulkan.h>
#include <SDL3/SDL.h>

bool geometry(const QVariantMap&,const QString&,const std::function<void(QVector3D,QVector3D,QVector3D,QColor)>&);
QString convertModel(const QString&,const QString&);
QVariantMap partInfo(const QString&,int);
void clearParts();
bool largeCharacter(const QString &path);
QString characterCache(const QString &path);
int prepareCharacter(const QString &path);
extern "C" {
int crear();
void quitar(int);
void config(int,float,float,float,float,float,float,int,int,float,float,float,float);
void cuerpoOpciones(int,int,int,int,int,float,float,float,float,float,float,int);
void activarCuerpo(int,int);
void personajeCapas(int,int);
const int MAXC=32768;
struct CuerpoVista { float x,y,z,w,h,d,ox,oy,oz,rx,ry,rz;
                     bool activo,dinamico,solido,trigger,visible; int capa,mascara,forma; };
const CuerpoVista &cuerpoVista(int);
int numeroCuerpos();
void lanzar(int,float,float,float);
void reiniciar();
void colocar(float,float,float);
void moverCuerpo(int,float,float,float);
void impulso(float);
void mundo(float,float);
void capsula(float,float,float);
void paso(float,float,int,float);
float posX(); float posY(); float posZ();
float cx(int); float cy(int); float cz(int);
float *mallaIni(int,int);
void mallaFin(int);
}

class Motor : public QObject {
    Q_OBJECT
    QString current;
    QProcess preview;
    QProcess optimizer;
    QStringList jobs;
    QHash<QString,bool> characters;
    QSet<QString> failed;
    bool heavy(const QString &path){
        if(path.isEmpty()||QFileInfo(path).size()<96*1024*1024)return false;
        auto key=characterCache(path);
        if(!characters.contains(key))characters[key]=largeCharacter(path);
        return characters.value(key);
    }
    void startJob(){
        if(jobs.isEmpty())return;
        emit notice("Optimizando en segundo plano: "+QFileInfo(jobs.first()).fileName());
        optimizer.start(qApp->applicationFilePath(),{"--prepare-character",jobs.first()});
    }
    void finishJob(int result){
        if(jobs.isEmpty())return;
        auto path=jobs.takeFirst(),cache=characterCache(path);
        auto detail=QString::fromUtf8(optimizer.readAllStandardError()).trimmed().right(240);
        if(result||!QFileInfo(cache).isFile()){
            failed.insert(cache);
            emit notice("No se cargó el personaje: "+detail+" · Revisa el inspector");
        }else emit notice("Personaje optimizado: "+detail);
        emit modelReady();
        startJob();
    }
    QString renderAsset(const QVariantMap &o){
        auto path=asset(o["modelo"].toString());
        if(o.value("pieza",-1).toInt()>=0||!heavy(path))return path;
        auto file=characterCache(path);
        return QFileInfo(file).isFile()?file:QString();
    }
    SDL_Gamepad *pad=nullptr;
    QVector<int> bodies;
    QHash<int,int> dynamic, colliders;
    int playerIndex=-1;
    QJSEngine js;
    QNetworkAccessManager network;
    struct Script { int index; QJSValue fn, object; };
    QList<Script> scripts;

    static bool write(const QString &path,const QByteArray &data) {
        QSaveFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(data)==data.size() && f.commit();
    }
    QString asset(QString name) const {
        if(current.isEmpty() || !QDir::isRelativePath(name)) return {};
        auto base=QFileInfo(current).canonicalPath();
        auto path=QFileInfo(base+"/"+name).canonicalFilePath();
        return path.startsWith(base+"/") && QFileInfo(path).isFile()?path:QString();
    }
    bool copyAssets(const QVariantMap &scene,QString folder,bool runtime=false) {
        QSet<QString> files;
        for(auto v:scene["objetos"].toList()){
            auto o=v.toMap();
            if(!o["modelo"].toString().isEmpty()) files.insert(o["modelo"].toString());
            if(!o["imagenNativa"].toString().isEmpty())files.insert(o["imagenNativa"].toString());
            auto clip=o["audio"].toMap()["clip"].toString();
            if(!asset(clip).isEmpty())files.insert(clip);
            for(auto s:o["scripts"].toStringList()) if(s!="scripts/controlador-jugador.js") files.insert(s);
        }
        for(auto name:files){
            auto src=asset(name), dst=QDir::cleanPath(folder+"/"+name);
            if(runtime&&heavy(src))src=characterCache(src);
            if(src.isEmpty() || !dst.startsWith(folder+"/") || QFileInfo(dst).exists()
               || !QDir().mkpath(QFileInfo(dst).path()) || !QFile::copy(src,dst)){
                emit notice("No se pudo copiar "+name); return false;
            }
        }
        return true;
    }
public:
    QString startFile;
    bool game=false,test=false;
    Motor(){
        auto env=QProcessEnvironment::systemEnvironment();
        env.insert("QT_FORCE_STDERR_LOGGING","1");optimizer.setProcessEnvironment(env);
        connect(&optimizer,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status){
            finishJob(status==QProcess::NormalExit?code:1);
        });
        connect(&optimizer,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
            if(e==QProcess::FailedToStart)finishJob(1);
        });
        SDL_Init(SDL_INIT_GAMEPAD);
        connect(&preview,&QProcess::errorOccurred,this,[this]{emit notice(preview.errorString());});
        connect(&preview,&QProcess::finished,this,[this](int code){
            if(code) emit notice(QString::fromUtf8(preview.readAllStandardError()).right(250));
        });
    }
    ~Motor(){
        optimizer.disconnect(this);
        if(optimizer.state()!=QProcess::NotRunning){optimizer.kill();optimizer.waitForFinished(1000);}
        clearParts();
        if(preview.state()!=QProcess::NotRunning){preview.terminate();preview.waitForFinished(1000);}
        if(pad) SDL_CloseGamepad(pad);
        SDL_Quit();
    }
    Q_INVOKABLE QString uid(){ return QUuid::createUuid().toString(QUuid::WithoutBraces); }
    Q_INVOKABLE int bodyCount(){return numeroCuerpos();}
    Q_INVOKABLE QVariantList collisionState(){
        QVariantList out;
        for(int i=0;i<numeroCuerpos();i++){
            auto &b=cuerpoVista(i);
            if(!b.activo)continue;
            int objectIndex=-1;
            for(auto it=colliders.cbegin();it!=colliders.cend();++it)
                if(it.value()==i){objectIndex=it.key();break;}
            out<<QVariantMap{{"id",objectIndex},{"x",b.x},{"y",b.y},{"z",b.z},{"w",b.w},{"h",b.h},{"d",b.d},
                {"ox",b.ox},{"oy",b.oy},{"oz",b.oz},{"rx",b.rx},{"ry",b.ry},{"rz",b.rz},{"forma",b.forma},
                {"dinamico",b.dinamico},{"trigger",b.trigger},{"capa",b.capa},{"mascara",b.mascara}};
        }
        return out;
    }
    Q_INVOKABLE QQuick3DGeometry *wireBox(float w,float h,float d){
        static QHash<QString,QQuick3DGeometry*> cache;
        auto key=QString::number(w, 'g', 4)+','+QString::number(h, 'g', 4)+','+QString::number(d, 'g', 4);
        if(cache.contains(key))return cache.value(key);
        float x=w*50,y=h*50,z=d*50;
        float v[24][3]={
            {-x,-y,-z},{x,-y,-z},{x,y,-z},{-x,y,-z},
            {-x,-y,z},{x,-y,z},{x,y,z},{-x,y,z}
        };
        static const int e[12][2]={{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
        QByteArray verts,inds;
        for(auto &edge:e){
            int start=verts.size()/12;
            for(int k=0;k<2;k++)verts.append(reinterpret_cast<const char*>(v[edge[k]]),12);
            int i=qToLittleEndian(start),j=qToLittleEndian(start+1);
            inds.append(reinterpret_cast<const char*>(&i),4);
            inds.append(reinterpret_cast<const char*>(&j),4);
        }
        auto g=new QQuick3DGeometry();
        QQmlEngine::setObjectOwnership(g,QQmlEngine::CppOwnership);
        using A=QQuick3DGeometry::Attribute;
        g->setPrimitiveType(QQuick3DGeometry::PrimitiveType::Lines);
        g->setBounds(QVector3D(-x,-y,-z),QVector3D(x,y,z));g->setStride(12);
        g->addAttribute(A::PositionSemantic,0,A::F32Type);
        g->addAttribute(A::IndexSemantic,0,A::U32Type);
        g->setVertexData(verts);g->setIndexData(inds);
        if(cache.size()>256){qDeleteAll(cache);cache.clear();}
        cache.insert(key,g);return g;
    }
    Q_INVOKABLE QString pickModel(QString currentFile){
        auto base=current.isEmpty()?QString():QFileInfo(current).absolutePath();
        return QFileDialog::getOpenFileName(nullptr,"Elegir modelo del personaje",base,
            "Modelos (*.glb *.gltf *.obj *.fbx *.stl)");
    }
    Q_INVOKABLE QString importCharacterModel(QString source){
        if(source.isEmpty()||current.isEmpty())return {};
        auto base=QFileInfo(current).canonicalPath();
        auto name="modelos/"+uid()+".glb";
        if(!QDir().mkpath(base+"/modelos")||QFileInfo(base+"/modelos").isSymLink()){emit notice("No se pudo crear modelos/");return {};}
        if(source.endsWith(".glb",Qt::CaseInsensitive)){
            if(!QFile::copy(source,base+"/"+name)){emit notice("No se pudo copiar el personaje");return {};}
        }else{
            auto error=convertModel(source,base+"/"+name);
            if(!error.isEmpty()){emit notice(error);return {};}
        }
        return name;
    }
    Q_INVOKABLE QString path(){return current;}
    Q_INVOKABLE bool character(QString name){return heavy(asset(name));}
    Q_INVOKABLE QUrl modelUrl(QString name){
        auto path=asset(name);
        if(!heavy(path))return QUrl::fromLocalFile(path);
        auto file=characterCache(path);
        if(QFileInfo(file).isFile())return QUrl::fromLocalFile(file);
        if(!failed.contains(file)&&!jobs.contains(path)){
            jobs.append(path);
            if(jobs.size()==1)startJob();
        }
        return {};
    }
    Q_INVOKABLE QString characterInfo(QString name){
        auto src=asset(name),file=characterCache(src);
        if(failed.contains(file))return "No compatible · revisa la consola";
        if(!QFileInfo(file).isFile())return "Preparando copia ligera…";
        return QString("%1 → %2 MiB · Texturas ≤ 1024 px").arg(QFileInfo(src).size()>>20).arg(QFileInfo(file).size()>>20);
    }
    Q_INVOKABLE bool ready(const QVariantMap &scene){
        for(auto v:scene["objetos"].toList()){
            auto o=v.toMap();auto name=o["modelo"].toString();
            if(name.isEmpty()||o.value("pieza",-1).toInt()>=0||!heavy(asset(name)))continue;
            if(modelUrl(name).isEmpty()){emit notice(name+": "+characterInfo(name));return false;}
        }
        return true;
    }
    Q_INVOKABLE void clear(){current.clear();clearParts();}
    Q_INVOKABLE QVariantMap part(QString file,int index){return partInfo(asset(file),index);}
    Q_INVOKABLE QVariantMap templates(){
        QFile f(":/templates.json");if(!f.open(QIODevice::ReadOnly))return {};
        return QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
    }
    Q_INVOKABLE QVariantMap mesh(QString file,int index,QQuick3DObject *scene){
        auto data=file.startsWith(":/forms/")?partInfo(file,0):part(file,index);
        auto g=data["geometry"].value<QQuick3DGeometry*>();
        if(g && scene && g->parentItem()!=scene)g->setParentItem(scene);
        return data;
    }
    Q_INVOKABLE QStringList list(QString folder){
        if(current.isEmpty())return {};
        auto base=QFileInfo(current).canonicalPath();
        auto path=QFileInfo(base+"/"+folder).canonicalFilePath();
        if(path!=base&&!path.startsWith(base+"/"))return {};
        QDir dir(path);
        auto names=dir.entryInfoList(QDir::Dirs|QDir::Files|QDir::NoDotAndDotDot|QDir::NoSymLinks,QDir::DirsFirst|QDir::Name);
        QStringList result;
        for(auto &entry:names)
            if(entry.absoluteFilePath()!=current)result<<entry.fileName()+(entry.isDir()?"/":"");
        return result;
    }
    Q_INVOKABLE QStringList projects(){
        QDir base(QDir::homePath()+"/Documentos/MiMotor");
        QStringList files;
        for(auto dir:base.entryList(QDir::Dirs|QDir::NoDotAndDotDot)){
            auto path=base.filePath(dir+"/proyecto.json");
            if(QFile::exists(path))files<<path;
        }
        return files;
    }
    Q_INVOKABLE void reveal(){if(!current.isEmpty())QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(current).absolutePath()));}
    Q_INVOKABLE QString input(QString title,QString initial){
        return QInputDialog::getText(nullptr,"Glados",title,QLineEdit::Normal,initial).trimmed();
    }
    Q_INVOKABLE QString capture(){return QFileDialog::getSaveFileName(nullptr,"Captura de pantalla","escena.png","PNG (*.png)");}
    Q_INVOKABLE QString text(QString file){
        QFile f(asset(file));
        if(f.size()<4000000&&f.open(QIODevice::ReadOnly))return QString::fromUtf8(f.readAll());
        return {};
    }
    Q_INVOKABLE bool store(QString name,QString data,bool folder,bool replace){
        if(current.isEmpty()||name.isEmpty()||name.contains("..")||name.startsWith("/"))return false;
        auto base=QFileInfo(current).canonicalPath();
        QFileInfo dest(base+"/"+name);
        auto parent=dest.canonicalPath();
        if((parent!=base&&!parent.startsWith(base+"/"))||dest.isSymLink()||dest.absoluteFilePath()==current)return false;
        if(!replace&&dest.exists()){emit notice("Ese nombre ya existe");return false;}
        if(folder)return QDir().mkdir(dest.filePath());
        if(!QStringList{"js","txt","json"}.contains(dest.suffix().toLower()))return false;
        return write(dest.filePath(),data.toUtf8());
    }
    Q_INVOKABLE void importFiles(){
        if(current.isEmpty())return;
        for(auto src:QFileDialog::getOpenFileNames(nullptr,"Importar recursos",{},"Recursos (*.js *.txt *.json *.png *.jpg *.jpeg *.webp *.glb *.wav *.ogg *.mp3)")){
            if(!QFile::copy(src,QFileInfo(current).canonicalPath()+"/"+QFileInfo(src).fileName()))
                emit notice("No se pudo copiar "+src+" (comprueba si ya existe)");
        }
    }
    Q_INVOKABLE void ask(QString key,QString model,QString message){
        if(key.isEmpty()||message.isEmpty()){emit answer("Introduce tu clave y una consulta.");return;}
        QNetworkRequest req(QUrl("https://api.anthropic.com/v1/messages"));
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        req.setRawHeader("x-api-key",key.toUtf8());
        req.setRawHeader("anthropic-version","2023-06-01");req.setTransferTimeout(60000);
        QJsonObject data{{"model",model},{"max_tokens",2048},{"messages",QJsonArray{QJsonObject{{"role","user"},{"content",message}}}}};
        auto reply=network.post(req,QJsonDocument(data).toJson());
        connect(reply,&QNetworkReply::finished,this,[this,reply]{
            auto obj=QJsonDocument::fromJson(reply->readAll()).object();
            auto result=obj["error"].toObject()["message"].toString();
            for(auto block:obj["content"].toArray())result+=block.toObject()["text"].toString();
            emit answer(result.isEmpty()?reply->errorString():result);
            reply->deleteLater();
        });
    }
    Q_INVOKABLE bool discard(){
        return QMessageBox::question(nullptr,"Glados","¿Descartar los cambios sin guardar?",
          QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
    }
    Q_INVOKABLE QVariantMap open(QString file){
        if(file.isEmpty()) file=QFileDialog::getOpenFileName(nullptr,"Abrir proyecto",{},"Proyecto (*.json)");
        if(file.isEmpty()) return {};
        QFile f(file);
        if(f.open(QIODevice::ReadOnly)){
            auto obj=QJsonDocument::fromJson(f.readAll()).object();
            if(obj["objetos"].isArray()){
                for(auto v:obj["objetos"].toArray()) if(!v.isObject()){emit notice("Objeto inválido");return {};}
                if(current!=QFileInfo(f).absoluteFilePath())clearParts();
                current=QFileInfo(f).absoluteFilePath();
                return obj.toVariantMap();
            }
        }
        emit notice("No se pudo abrir "+file); return {};
    }
    Q_INVOKABLE bool save(QVariantMap data,bool as){
        QString dest=current;
        if(test&&current.isEmpty()&&qEnvironmentVariableIsSet("GLADOS_TEST_DIR"))
            dest=qEnvironmentVariable("GLADOS_TEST_DIR")+"/escena.json";
        else if(as||dest.isEmpty()) dest=QFileDialog::getSaveFileName(nullptr,"Guardar escena","proyecto.json","Proyecto (*.json)");
        if(dest.isEmpty()) return false;
        if(!dest.endsWith(".json",Qt::CaseInsensitive))dest+=".json";
        if(!current.isEmpty() && QFileInfo(dest).absolutePath()!=QFileInfo(current).absolutePath()
            && !copyAssets(data,QFileInfo(dest).absolutePath()))return false;
        if(!write(dest,QJsonDocument::fromVariant(data).toJson())){emit notice("No se pudo guardar");return false;}
        current=dest; return true;
    }
    Q_INVOKABLE QString importModel(){
        auto src=QFileDialog::getOpenFileName(nullptr,"Importar modelo autocontenido",{},"Modelos (*.glb *.gltf *.obj *.fbx *.stl)");
        if(src.isEmpty()) return {};
        auto name="modelos/"+uid()+".glb";
        auto base=QFileInfo(current).canonicalPath();
        if(!QDir().mkpath(base+"/modelos") || QFileInfo(base+"/modelos").isSymLink()){
            emit notice("No se pudo importar el archivo");return {};
        }
        if(src.endsWith(".glb",Qt::CaseInsensitive)){
            if(!QFile::copy(src,base+"/"+name)){emit notice("No se pudo copiar el GLB");return {};}
        }else{
            auto error=convertModel(src,base+"/"+name);
            if(!error.isEmpty()){emit notice(error);return {};}
        }
        return name;
    }
    Q_INVOKABLE QUrl url(QString name){return QUrl::fromLocalFile(asset(name));}
    Q_INVOKABLE QString localPath(QString name){return asset(name);}
    Q_INVOKABLE QVariantList workspace(){
        return QSettings("Glados","Editor16").value("workspace").toList();
    }
    Q_INVOKABLE bool storeWorkspace(QVariantList values){
        QSettings prefs("Glados","Editor16");
        if(values.isEmpty())prefs.remove("workspace");
        else prefs.setValue("workspace",values);
        prefs.sync();
        return prefs.status()==QSettings::NoError;
    }
    Q_INVOKABLE QString pickColor(QColor initial){
        const auto color=QColorDialog::getColor(initial,nullptr,"Seleccionar color");
        return color.isValid()?color.name():QString();
    }
    Q_INVOKABLE bool exportGame(QVariantMap scene,QString dir){
        if(!ready(scene))return false;
        if(dir.isEmpty())dir=QFileDialog::getExistingDirectory(nullptr,"Carpeta de destino para Juego-Glados");
        if(dir.isEmpty())return false;
        auto folder=QDir(dir).absoluteFilePath("Juego-Glados");
        if(!QDir().mkdir(folder)){emit notice("Elige otro destino: no se sobrescribe Juego-Glados.");return false;}
        auto lib=qApp->applicationDirPath()+"/native/";
        if(QFile::exists(lib+"libassimp.so.6")){
            if(!QDir().mkdir(folder+"/native")||!QFile::copy(lib+"libassimp.so.6",folder+"/native/libassimp.so.6")
               ||!QFile::copy(lib+"ASSIMP-LICENSE",folder+"/native/ASSIMP-LICENSE")){
                emit notice("No se pudo copiar Assimp");return false;
            }
        }
        if(!QFile::copy(lib+"MESHOPTIMIZER-LICENSE",folder+"/native/MESHOPTIMIZER-LICENSE")
           || !copyAssets(scene,folder,true) || !write(folder+"/proyecto.json",QJsonDocument::fromVariant(scene).toJson())
           || !QFile::copy(qApp->applicationFilePath(),folder+"/Juego")){
            emit notice("Exportación incompleta: revisa los recursos y permisos.");return false;
        }
        emit notice("Juego exportado: "+folder+"/Juego"); return true;
    }
    Q_INVOKABLE QVariantList gamepad(){
        SDL_UpdateGamepads();
        if(pad&&!SDL_GamepadConnected(pad)){SDL_CloseGamepad(pad);pad=nullptr;}
        if(!pad){
            int n=0; auto ids=SDL_GetGamepads(&n);
            if(n)pad=SDL_OpenGamepad(ids[0]);
            SDL_free(ids);
        }
        if(!pad)return {};
        QVariantList result;
        for(int i=0;i<4;i++)result<<SDL_GetGamepadAxis(pad,SDL_GamepadAxis(i))/32768.;
        constexpr int buttons[]={0,1,2,3,9,10,-1,-2,4,6,7,8,11,12,13,14};
        for(int b:buttons)result<<(b>=0?SDL_GetGamepadButton(pad,SDL_GamepadButton(b)):
           SDL_GetGamepadAxis(pad,b==-1?SDL_GAMEPAD_AXIS_LEFT_TRIGGER:SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>12000);
        return result;
    }
    Q_INVOKABLE void stop(){
        for(auto it=bodies.crbegin();it!=bodies.crend();++it)quitar(*it);
        bodies.clear();dynamic.clear();colliders.clear();scripts.clear();playerIndex=-1;reiniciar();
    }
    Q_INVOKABLE void respawn(QVariantMap o){colocar(o["x"].toFloat(),o["y"].toFloat()-1,o["z"].toFloat());}
    Q_INVOKABLE void setPlayer(QVariantMap o){
        colocar(o["x"].toFloat(),o["y"].toFloat()-1,o["z"].toFloat());
    }
    Q_INVOKABLE void jump(float power){impulso(power);}
    Q_INVOKABLE void moveCollider(int index,QVector3D p){
        if(colliders.contains(index))moverCuerpo(colliders[index],p.x(),p.y(),p.z());
    }
    Q_INVOKABLE bool exportAnimations(QVariantList clips){
        if(clips.isEmpty())return false;
        auto path=QFileDialog::getSaveFileName(nullptr,"Exportar animaciones","animaciones.json","JSON (*.json)");
        return !path.isEmpty()&&write(path,QJsonDocument(QJsonObject{{"version",1},{"animaciones",QJsonArray::fromVariantList(clips)}}).toJson());
    }
    Q_INVOKABLE QVariantList importAnimations(){
        QFile f(QFileDialog::getOpenFileName(nullptr,"Importar animaciones",{},"JSON (*.json)"));
        if(!f.open(QIODevice::ReadOnly))return {};
        auto doc=QJsonDocument::fromJson(f.readAll());
        return (doc.isArray()?doc.array():doc.object()["animaciones"].toArray()).toVariantList();
    }
    Q_INVOKABLE bool previewOk(){return preview.state()==QProcess::NotRunning && preview.exitCode()==0 && preview.readAllStandardOutput().contains("READY");}
    Q_INVOKABLE QStringList modes(){
        QStringList list={"Nativa","75 %","50 %","FSR 3.1 · Calidad","FSR 3.1 · Equilibrado","FSR 3.1 · Rendimiento"};
        if(QFile::exists(QDir::homePath()+"/.local/share/glados/dlss/glados_vkrt"))
            list<< "DLSS · Calidad"<<"DLSS · Equilibrado"<<"DLSS · Rendimiento";
        return list;
    }
    Q_INVOKABLE void raytrace(QVariantMap scene,QMatrix4x4 camera,double fov,int mode){
        if(preview.state()!=QProcess::NotRunning){emit notice("Cierra la vista RTX anterior con Esc");return;}
        if(mode<0 || mode>=modes().size())return;
        auto folder=qApp->applicationDirPath()+"/resources/app/native";
        if(!QDir(folder).exists())folder=qApp->applicationDirPath()+"/native";
        if(mode>=6)folder=QDir::homePath()+"/.local/share/glados/dlss";
        QString program=folder+(mode>=3&&mode<6?"/glados_fsr":"/glados_vkrt");
        if(!QFile::exists(program)){emit notice("No se encuentra "+program);return;}
        const QStringList flags={"--native","--scale-75","--scale-50","--fsr-quality","--fsr-balanced","--fsr-performance",
            "--dlss-quality","--dlss-balanced","--dlss-performance"};
        const auto rt=scene["raytracing"].toMap();
        QVector<float> data{0,rt.value("muestras",1).toFloat(),float(rt.value("denoiser",true).toBool()),
             float(1/tan(qDegreesToRadians(fov/2))),float(rt.value("sombras",true).toBool()),
             rt.value("reflejos",true).toBool()?rt.value("rebotes",2).toFloat():0,rt.value("distancia",100).toFloat()};
        auto view=camera.inverted();
        int omitted=0;
        for(auto v:scene["objetos"].toList()){
            const auto o=v.toMap();
            if(o["tipo"]=="camara" || !o.value("activo",true).toBool() || !o.value("visible",true).toBool() ||
               o["oculto"].toBool() || o["forma"]=="vacio")continue;
            auto reflectivity=o["metalico"].toFloat()*(1-o.value("rugosidad",.65).toFloat());
            if(!geometry(o,renderAsset(o),[&](auto a,auto b,auto c,QColor color){
                if(data[0]>1000000)return;
                for(auto p:{a,b,c}){
                    auto q=view.map(p*100)/100;
                    data<<q.x()<<q.y()<<q.z()+2.5f;
                }
                data<<float(color.rgb()&0xffffff)<<reflectivity;
                ++data[0];
            }))++omitted;
            if(data[0]>1000000){emit notice("RTX admite hasta un millón de triángulos.");return;}
        }
        if(!data[0]){emit notice("No hay geometría compatible con RTX.");return;}
        auto env=QProcessEnvironment::systemEnvironment();
        env.insert("GLADOS_SHADER_DIR",folder+"/shaders");
        preview.setProcessEnvironment(env);
        QStringList args={"--mesh"};
        if(test)args<<"--test";
        args<<flags[mode];
        preview.start(program,args);
        preview.write(reinterpret_cast<const char*>(data.constData()),data.size()*sizeof(float));
        preview.closeWriteChannel();
        emit notice(QString("RTX · %1 caras · %2 omitidos · %3").arg(data[0]).arg(omitted).arg(modes()[mode]));
    }
    Q_INVOKABLE bool begin(QVariantMap scene){
        stop();
        auto settings=scene["mundo"].toMap();
        mundo(settings.value("gravedad",-20).toFloat(),settings.value("salto",7).toFloat());
        capsula(settings.value("radio",.35).toFloat(),settings.value("altoCuerpo",2).toFloat(),settings.value("escalon",.45).toFloat());
        personajeCapas(settings.value("capa",1).toInt(),settings.value("mascara",0xffff).toInt());
        auto collision=settings["colision"].toMap();
        int i=-1;
        for(auto v:scene["objetos"].toList()){
            ++i;
            auto o=v.toMap();
            if(!o.value("activo",true).toBool())continue;
            auto type=o["tipo"].toString();
            float x=o["x"].toFloat(),y=o["y"].toFloat(),z=o["z"].toFloat();
            if(type=="jugador"){playerIndex=i;colocar(x,y-1,z);}
            else if(type!="camara" && (o.value("solido",true).toBool()||o["dinamico"].toBool()
                || o["colision"].toMap().value("activa",true).toBool())){
                auto col=o["colision"].typeId()==QMetaType::QVariantMap?o["colision"].toMap():QVariantMap{};
                bool solido=col.value("solido",o.value("solido",true).toBool()).toBool();
                bool dyn=col.value("dinamico",o["dinamico"].toBool()).toBool();
                int id=crear();
                if(id<0){emit notice("Máximo de cuerpos superado");stop();return false;}
                bodies<<id;
                config(id,x,y,z,
                    col.value("ancho",o.value("ancho",1)).toFloat(),
                    col.value("alto",o.value("alto",1)).toFloat(),
                    col.value("fondo",o.value("fondo",1)).toFloat(),
                    dyn,solido,col.value("gravedad",o.value("gravedad",1)).toFloat(),
                    col.value("rebote",o.value("rebote",0)).toFloat(),
                    col.value("friccion",o.value("friccion",4)).toFloat(),
                    col.value("masa",o.value("masa",1)).toFloat());
                auto offset=col["pos"].toList(),crot=col["rot"].toList();
                bool legacyMesh=o["colision"].typeId()==QMetaType::QString && o["colision"].toString()=="malla";
                auto shapeName=col.value("forma",(o["modelo"].toString().isEmpty()||o.value("pieza",-1).toInt()>=0)&&!legacyMesh?"caja":"malla").toString();
                int shape=shapeName=="esfera"?1:shapeName=="cilindro"?2:shapeName=="cono"?3:shapeName=="malla"?4:0;
                cuerpoOpciones(id,col.value("capa",1).toInt(),col.value("mascara",0xffff).toInt(),
                    col.value("trigger",false).toBool(),col.value("visible",true).toBool(),
                    offset.size()==3?offset[0].toFloat():0,offset.size()==3?offset[1].toFloat():0,
                    offset.size()==3?offset[2].toFloat():0,
                    crot.size()==3?crot[0].toFloat():0,crot.size()==3?crot[1].toFloat():0,
                    crot.size()==3?crot[2].toFloat():0,shape);
                if(!col.value("activa",true).toBool())activarCuerpo(id,false);
                auto vel=col["velocidad"].toList();
                if(vel.size()==3)lanzar(id,vel[0].toFloat(),vel[1].toFloat(),vel[2].toFloat());
                if(dyn)dynamic[i]=id;
                bool meshOk=false;
                if(shapeName!="caja"&&shapeName!="esfera"&&shapeName!="cilindro"&&shapeName!="cono"&&!dyn){
                    QVector<float> mesh;
                    bool ok=false;
                    if(shapeName=="malla")ok=geometry(o,renderAsset(o),[&](auto a,auto b,auto c,QColor){
                        if(mesh.size()<=36000000)for(auto p:{a,b,c})mesh<<p.x()<<p.y()<<p.z();
                    });
                    else {
                        auto spec=QVariantMap(o);
                        spec["forma"]=shapeName;
                        spec["modelo"]=QString();spec.remove("pieza");
                        ok=geometry(spec,{},[&](auto a,auto b,auto c,QColor){
                            for(auto p:{a,b,c})mesh<<p.x()<<p.y()<<p.z();
                        });
                    }
                    int count=(mesh.size()/9+63)/64*64;
                    auto dst=ok&&count?mallaIni(id,count):nullptr;
                    if(dst){
                        std::copy(mesh.begin(),mesh.end(),dst);
                        for(int j=mesh.size();j<count*9;j++)dst[j]=dst[j-9];
                        mallaFin(id);
                        meshOk=true;
                    } else {
                        // Compatibilidad: si la malla no está disponible (piezas no cargadas aún),
                        // usar caja para no dejar el objeto sin colisión.
                        cuerpoOpciones(id,col.value("capa",1).toInt(),col.value("mascara",0xffff).toInt(),
                            col.value("trigger",false).toBool(),col.value("visible",true).toBool(),
                            offset.size()==3?offset[0].toFloat():0,offset.size()==3?offset[1].toFloat():0,
                            offset.size()==3?offset[2].toFloat():0,
                            crot.size()==3?crot[0].toFloat():0,crot.size()==3?crot[1].toFloat():0,
                            crot.size()==3?crot[2].toFloat():0,0);
                        emit notice("Colisión de malla no disponible, usando caja: "+o["nombre"].toString());
                    }
                }
                colliders[i]=id;
            }
            QString code=o["codigoNativo"].toString();
            for(const auto &name:o["scripts"].toStringList()){
                if(name=="scripts/controlador-jugador.js" || !name.endsWith(".js"))continue;
                QFile f(asset(name));
                if(f.open(QIODevice::ReadOnly))code+="\n"+QString::fromUtf8(f.readAll());
            }
            if(code.trimmed().isEmpty())continue;
            auto fn=js.evaluate("(function(objeto,dt,personaje,acciones,prev){"
                "const api={accion:n=>!!acciones[n],pulsada:n=>acciones[n]&&!prev[n],soltada:n=>!acciones[n]&&prev[n]};\n"+code+"\n})");
            if(fn.isError()){emit notice(fn.toString());stop();return false;}
            if(!o.contains("rot"))o["rot"]=QVariantList{0,0,0};
            if(!o.contains("visible"))o["visible"]=true;
            scripts.push_back({i,fn,js.toScriptValue(o)});
        }
        return true;
    }
    Q_INVOKABLE QVariantList tick(double dt,double vx,double vz,bool jump,QVariantMap actions,QVariantMap prev){
        if(!std::isfinite(vx+vz+dt))return {};
        paso(std::clamp(vx,-100.,100.),std::clamp(vz,-100.,100.),jump,dt);
        QVariantList out;
        out<<QVariant(QVariantList{-1,posX(),posY()+1,posZ()});
        for(auto it=dynamic.begin();it!=dynamic.end();++it)
            out<<QVariant(QVariantList{it.key(),cx(it.value()),cy(it.value()),cz(it.value())});
        for(auto &s:scripts){
            if(!s.fn.isCallable())continue;
            auto keys=actions;
            for(auto it=actions.cbegin();it!=actions.cend();++it)
                if(it.key().startsWith(QString::number(s.index)+":"))keys[it.key().section(':',1)]=it.value();
            auto old=prev;
            for(auto it=prev.cbegin();it!=prev.cend();++it)
                if(it.key().startsWith(QString::number(s.index)+":"))old[it.key().section(':',1)]=it.value();
            QVariantMap player{{"position",QVariantMap{{"x",posX()},{"y",posY()},{"z",posZ()}}}};
            if(s.index==playerIndex || dynamic.contains(s.index)){
                bool person=s.index==playerIndex;
                int id=dynamic.value(s.index);
                s.object.setProperty("x",person?posX():cx(id));
                s.object.setProperty("y",person?posY()+1:cy(id));
                s.object.setProperty("z",person?posZ():cz(id));
            }
            auto position=[&]{return QVector3D(s.object.property("x").toNumber(),s.object.property("y").toNumber(),s.object.property("z").toNumber());};
            const auto before=position();
            auto result=s.fn.call({s.object,dt,js.toScriptValue(player),js.toScriptValue(keys),js.toScriptValue(old)});
            if(result.isError()){emit notice(result.toString());s.fn=QJSValue();continue;}
            const auto p=position();
            if(!std::isfinite(p.lengthSquared())){emit notice("Coordenadas inválidas en script");s.fn=QJSValue();continue;}
            if(p!=before){
                if(s.index==playerIndex)colocar(p.x(),p.y()-1,p.z());
                else if(colliders.contains(s.index))moverCuerpo(colliders[s.index],p.x(),p.y(),p.z());
            }
            auto o=s.object;
            out<<QVariant(QVariantList{s.index,o.property("x").toNumber(),o.property("y").toNumber(),o.property("z").toNumber(),
                o.property("rot").toVariant(),o.property("visible").toBool()});
        }
        return out;
    }
signals:
    void modelReady();
    void notice(QString text);
    void answer(QString text);
};

int main(int argc,char **argv){
    if(argc==3&&QByteArray(argv[1])=="--prepare-character"){
        QCoreApplication app(argc,argv);
        return prepareCharacter(QFileInfo(app.arguments().last()).canonicalFilePath());
    }
    QApplication app(argc,argv);
    app.setApplicationName("Glados");
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
    QQuickStyle::setStyle("Basic");
    Motor motor;
    auto args=app.arguments();
    motor.game=args.contains("--game")||QFileInfo(app.applicationFilePath()).fileName()=="Juego";
    motor.test=args.contains("--test");
    if(motor.game)motor.startFile=app.applicationDirPath()+"/proyecto.json";
    for(int i=1;i<args.size();++i)if(args[i].endsWith(".json"))motor.startFile=args[i];
    QQmlApplicationEngine engine;
    auto context=engine.rootContext();
    context->setContextProperty("motor",&motor);
    context->setContextProperty("soloJuego",motor.game);
    context->setContextProperty("prueba",motor.test);
    context->setContextProperty("uiTest",args.contains("--ui-test"));
    context->setContextProperty("rutaInicial",motor.startFile);
    context->setContextProperty("destinoPrueba",qEnvironmentVariable("GLADOS_TEST_DIR"));
    engine.load(QUrl("qrc:/Editor.qml"));
    if(engine.rootObjects().isEmpty())return 2;
    auto window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QObject::connect(&motor,&Motor::notice,window,[window](QString text){
        QMetaObject::invokeMethod(window,[window,text]{window->setProperty("status",text);},Qt::QueuedConnection);
    });
    QObject::connect(window,&QQuickWindow::sceneGraphInitialized,window,[window]{
        auto ri=window->rendererInterface();
        auto gpu=static_cast<VkPhysicalDevice*>(ri->getResource(window,QSGRendererInterface::PhysicalDeviceResource));
        if(!gpu || ri->graphicsApi()!=QSGRendererInterface::Vulkan)qFatal("Vulkan no disponible");
        VkPhysicalDeviceProperties p{};
        vkGetPhysicalDeviceProperties(*gpu,&p);
        auto name=QString::fromUtf8(p.deviceName);
        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(*gpu,&memory);
        quint64 bytes=0;
        for(unsigned i=0;i<memory.memoryHeapCount;i++)
            if(memory.memoryHeaps[i].flags&VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)bytes+=memory.memoryHeaps[i].size;
        name+=QString("  ·  %1 MiB  ·  Vulkan %2.%3  ·  CPU %4 hilos")
            .arg(bytes>>20).arg(VK_API_VERSION_MAJOR(p.apiVersion)).arg(VK_API_VERSION_MINOR(p.apiVersion)).arg(QThread::idealThreadCount());
        qInfo()<<"Vulkan:"<<name;
        QMetaObject::invokeMethod(window,[window,name]{window->setProperty("gpu",name);},Qt::QueuedConnection);
    },Qt::DirectConnection);
    if(motor.test){
        QTimer::singleShot(15000,&app,[]{QCoreApplication::exit(5);});
        if(qEnvironmentVariableIsSet("GLADOS_CAPTURE"))QTimer::singleShot(motor.game?1800:450,window,[window]{
            window->grabWindow().scaledToWidth(720).save(qEnvironmentVariable("GLADOS_CAPTURE"));
        });
    }
    if(args.contains("--ui-test"))QTimer::singleShot(3200,window,[window]{
        if(!window->grabWindow().save(qEnvironmentVariable("GLADOS_CAPTURE")))QCoreApplication::exit(12);
        else QCoreApplication::quit();
    });
    return app.exec();
}
#include "main.moc"
