#include "JavaSession.hpp"
#include <QCryptographicHash>
#include <QPointer>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QQuaternion>
#include <QQuickItem>
#include <QMouseEvent>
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
#include <chrono>
#include <thread>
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
QString convertModel(const QString&,const QString&,bool motionOnly=false);
QVariantMap partInfo(const QString&,int);
void clearParts();
bool largeCharacter(const QString &path);
QString characterCache(const QString &path);
QString appendMotions(const QString &model,const QString &motion,const QString &destination,const QString &label);
int prepareCharacter(const QString &path);
extern "C" {
int crear();
float barrerCamara(float,float,float,float,float,float,float,float,float,int,int,int);
void quitar(int);
void config(int,float,float,float,float,float,float,int,int,float,float,float,float);
void cuerpoOpciones(int,int,int,int,int,float,float,float,float,float,float,int);
void personajeCapas(int,int);
void lanzar(int,float,float,float);
void reiniciar();
void colocar(float,float,float);
void moverCuerpo(int,float,float,float);
void impulso(float);
void mundo(float,float);
void capsula(float,float,float);
void cajaPersonaje(float,float,float,float);
void mostrarCuerpo(int,int);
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
    QHash<int,QVector3D> offsets;
    int playerIndex=-1;
    struct Controller {
        QVector3D size, feet;
        int layer=1, mask=0xffff;
        bool custom=false;
    };
    Controller defaults, playerBody;
    QHash<int,Controller> actorBoxes;
    float stepHeight=.45f;
    JavaSession java;
    QNetworkAccessManager network;
    QVariantMap firstFrame;
    QString savePath() const {
        if(current.isEmpty())return {};
        auto key=QCryptographicHash::hash(current.toUtf8(),QCryptographicHash::Sha256).toHex();
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/saves/"+key+".json";
    }
    QStringList javaFiles(const QVariantMap &o)const{
        QStringList files;
        for(auto path:o.value("scripts").toStringList())if(path.endsWith(".java"))files<<path;
        for(auto key:{"controlJava","comportamientoJava"})
            if(!o.value(key).toString().isEmpty())files<<o.value(key).toString();
        return files;
    }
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
        const auto hdr=scene.value("entornoHDR").toString();
        if(!hdr.isEmpty())files.insert(hdr);
        for(auto v:scene["objetos"].toList()){
            auto o=v.toMap();
            if(!o["modelo"].toString().isEmpty()) files.insert(o["modelo"].toString());
            if(!o["imagenNativa"].toString().isEmpty())files.insert(o["imagenNativa"].toString());
            for(auto key:{"mapaNormal","mapaORM","mapaEmision"})
                if(!o.value(key).toString().isEmpty())files.insert(o.value(key).toString());
            auto clip=o["audio"].toMap()["clip"].toString();
            if(!asset(clip).isEmpty())files.insert(clip);
            for(auto s:javaFiles(o))files.insert(s);
            if(!runtime){
                for(auto s:o["scripts"].toStringList())if(!asset(s).isEmpty())files.insert(s);
                for(auto key:{"controlJS","comportamientoJS"})if(!asset(o.value(key).toString()).isEmpty())files.insert(o.value(key).toString());
            }
        }
        static const QRegularExpression media(R"(\.(wav|ogg|mp3|flac|srt|vtt)$)",QRegularExpression::CaseInsensitiveOption);
        std::function<void(QVariant)> dependencies=[&](QVariant v){
            if(v.typeId()==QMetaType::QVariantMap){for(auto x:v.toMap())dependencies(x);}
            else if(v.typeId()==QMetaType::QVariantList){for(auto x:v.toList())dependencies(x);}
            else if(v.typeId()==QMetaType::QString&&v.toString().contains(media))files.insert(v.toString());
        };
        for(auto key:{"director","dialogos","recursos","objetos"})dependencies(scene.value(key));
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
        java.report=[this](QString s){emit notice(s);};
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
        java.stop();
        optimizer.disconnect(this);
        if(optimizer.state()!=QProcess::NotRunning){optimizer.kill();optimizer.waitForFinished(1000);}
        clearParts();
        if(preview.state()!=QProcess::NotRunning){preview.terminate();preview.waitForFinished(1000);}
        if(pad) SDL_CloseGamepad(pad);
        SDL_Quit();
    }
    Q_INVOKABLE QString uid(){ return QUuid::createUuid().toString(QUuid::WithoutBraces); }
    // RuntimeLoader crea un Timeline por clip. Parar el reloj automático
    // permite previsualizar y jugar con el mismo esqueleto ya cargado.
    Q_INVOKABLE QVariantList poseNodes(QObject *loader){
        QVariantList result;
        if(loader)for(auto n:loader->findChildren<QObject*>())
            if(n->inherits("QQuick3DNode"))result.append(QVariant::fromValue(n));
        return result;
    }
    Q_INVOKABLE QQuaternion blendRotation(QQuaternion a,QQuaternion b,float t){
        return QQuaternion::slerp(a,b,t);
    }
    Q_INVOKABLE void solveChain(QObject *tip,QVector3D target,int depth,float weight){
        if(!tip)return;
        for(int pass=0;pass<4;++pass){
            QObject *joint=tip;
            for(int j=0;j<std::clamp(depth,1,8);++j){
                joint=joint->parent();
                if(!joint||!joint->inherits("QQuick3DNode")||joint->inherits("QQuick3DRuntimeLoader"))break;
                auto p=joint->property("scenePosition").value<QVector3D>();
                auto a=tip->property("scenePosition").value<QVector3D>()-p,b=target-p;
                if(a.isNull()||b.isNull())continue;
                auto delta=QQuaternion::rotationTo(a,b);
                auto world=joint->property("sceneRotation").value<QQuaternion>();
                auto local=joint->property("rotation").value<QQuaternion>();
                joint->setProperty("rotation",QQuaternion::slerp(local,local*world.conjugated()*delta*world,weight));
            }
        }
    }
    Q_INVOKABLE QVariantList motionTracks(QObject *loader){
        QVariantList result;
        if(!loader)return result;
        std::function<void(QObject*)> visit=[&](QObject *parent){
            for(auto child:parent->children()){
                if(child->inherits("QQuickTimeline")){
                    QString name;
                    for(auto clock:child->children())if(clock->inherits("QQuickTimelineAnimation")){
                        name=clock->objectName();
                        clock->setProperty("running",false);
                    }
                    child->setProperty("enabled",false);
                    double duration=child->property("endFrame").toDouble()/1000.;
                    if(name.isEmpty())name=QString("Clip %1").arg(result.size()+1);
                    result<<QVariantMap{{"name",name},{"duration",duration},{"timeline",QVariant::fromValue(child)}};
                }else if(child->inherits("QQuick3DNode"))visit(child);
            }
        };
        visit(loader);
        return result;
    }
    Q_INVOKABLE QString importMotion(QString model){
        const auto src=QFileDialog::getOpenFileName(nullptr,"Añadir animaciones del mismo esqueleto",
            QFileInfo(current).absolutePath(),"Animación (*.glb *.GLB *.fbx *.FBX *.Fbx)");
        if(src.isEmpty())return {};
        return addMotion(model,src);
    }
    QString addMotion(QString model,QString src){
        auto base=asset(model);
        if(base.isEmpty())return {};
        if(heavy(base))base=characterCache(base);
        QTemporaryDir tmp;
        QString label=QFileInfo(src).completeBaseName();
        if(src.endsWith(".fbx",Qt::CaseInsensitive)){
            if(!tmp.isValid())return {};
            auto converted=tmp.filePath("clip.glb");
            auto error=convertModel(src,converted,true);
            if(!error.isEmpty()){emit notice(error);return {};}
            src=converted;
        }
        auto folder=QFileInfo(current).canonicalPath()+"/modelos";
        if(QFileInfo(folder).isSymLink()||!QDir().mkpath(folder)){emit notice("No se pudo crear modelos/");return {};}
        auto name=uid()+".glb";
        auto error=appendMotions(base,src,folder+"/"+name,label);
        if(!error.isEmpty()){emit notice(error);return {};}
        return "modelos/"+name;
    }
    QPointer<QQuick3DGeometry> unitWire;
    Q_INVOKABLE int bodyCount() const {return bodies.size();}
    Q_INVOKABLE QQuick3DGeometry *wireBox(QQuick3DObject *root){
        if(unitWire)return unitWire;
        constexpr float x=50,y=50,z=50;
        float v[8][3]={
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
        auto g=new QQuick3DGeometry(root);
        QQmlEngine::setObjectOwnership(g,QQmlEngine::CppOwnership);
        using A=QQuick3DGeometry::Attribute;
        g->setPrimitiveType(QQuick3DGeometry::PrimitiveType::Lines);
        g->setBounds(QVector3D(-x,-y,-z),QVector3D(x,y,z));g->setStride(12);
        g->addAttribute(A::PositionSemantic,0,A::F32Type);
        g->addAttribute(A::IndexSemantic,0,A::U32Type);
        g->setVertexData(verts);g->setIndexData(inds);
        unitWire=g;return g;
    }
    Q_INVOKABLE QString pickModel(QString currentFile){
        auto base=current.isEmpty()?QString():QFileInfo(current).absolutePath();
        return QFileDialog::getOpenFileName(nullptr,"Elegir modelo del personaje",base,
            "Modelos (*.glb *.gltf *.obj *.fbx *.stl)");
    }
    Q_INVOKABLE QString importCharacterModel(QString source){
        if(source.isEmpty()||current.isEmpty())return {};
        auto base=QFileInfo(current).canonicalPath();
        const auto local=QFileInfo(source).canonicalFilePath();
        if(local.startsWith(base+"/")&&local.endsWith(".glb",Qt::CaseInsensitive))
            return QDir(base).relativeFilePath(local);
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
    // Límites en reposo, independientes de la animación y del pivote del GLB.
    // RuntimeLoader puede devolver una caja vacía en modelos con esqueleto.
    Q_INVOKABLE QVector2D actorBounds(QUrl source){
        const QString path=source.toLocalFile();
        if(path.isEmpty())return {};
        static QHash<QString,QVector2D> cache;
        const auto key=path+":"+QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch());
        if(!cache.contains(key)){
            float low=1e30f,high=-1e30f;
            geometry({{"modelo",path}},path,[&](auto a,auto b,auto c,QColor){
                low=std::min({low,a.y(),b.y(),c.y()});
                high=std::max({high,a.y(),b.y(),c.y()});
            });
            cache.insert(key,high>low?QVector2D(low,high):QVector2D());
        }
        return cache.value(key);
    }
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
    Q_INVOKABLE QVariantMap schema(QString path){
        const auto code=text(path);
        auto match=QRegularExpression("(?m)^\\s*//\\s*@props\\s+(\\{[^\\n]*\\})").match(code);
        return QJsonDocument::fromJson(match.captured(1).toUtf8()).object().toVariantMap();
    }
    Q_INVOKABLE QString templateJava(QString kind,QString name){
        if(kind=="control"||kind=="comportamiento"){
            QString base=kind=="control"?"Control":"Behavior";
            QFile f(":/java/"+base+".java");
            if(!f.open(QIODevice::ReadOnly))return {};
            return QString::fromUtf8(f.readAll()).replace("package glados;","import glados.*;")
                .replace("class "+base+" extends Script","class "+name+" extends "+base);
        }
        return "import glados.*;\n\n// @props {\"velocidad\":2.0,\"destino\":\"\"}\npublic class "+name+" extends Script {\n"
            "    public void onReady() { log(\"Listo: \" + self.name); }\n"
            "    public void onInteract(Entity actor) {\n"
            "        Entity target = reference(\"destino\");\n"
            "        if (target != null) target.visible(!target.flag(\"visible\", true));\n"
            "        game.emit(\"usado\", self.uid);\n    }\n"
            "    public void onUpdate(double dt) {\n"
            "        if (game.down(\"usar\")) self.move(self.x(), self.y()+number(\"velocidad\",2)*dt, self.z());\n"
            "    }\n}\n";
    }
    Q_INVOKABLE QString createScript(QString kind,QString name,QString content){
        if(current.isEmpty())return {};
        const auto dir=QFileInfo(current).canonicalPath()+"/scripts";
        if(QFileInfo(dir).isSymLink()||!QDir().mkpath(dir)){emit notice("No se pudo crear scripts/");return {};}
        if(content.isEmpty()){
            name.replace(QRegularExpression("[^a-zA-Z0-9_]+"),"_");
            name="G_"+kind+"_"+name.left(42)+"_"+uid().left(8);
            content=templateJava(kind,name);
        }
        auto path="scripts/"+name+".java";
        if(!store(path,content,false,false)){emit notice("No se pudo crear el script");return {};}
        return path;
    }
    Q_INVOKABLE QString attachScript(){
        auto base=QFileInfo(current).canonicalPath();
        auto path=QFileDialog::getOpenFileName(nullptr,"Vincular script",base,"Java 25 (*.java)");
        if(path.isEmpty())return {};
        auto relative=QDir(base).relativeFilePath(path);
        if(!asset(relative).isEmpty()&&!relative.startsWith("../"))return relative;
        QFile f(path);
        if(!f.open(QIODevice::ReadOnly)||f.size()>=4000000||!f.size()){emit notice("No se pudo leer el script");return {};}
        return createScript("script",QFileInfo(path).completeBaseName(),QString::fromUtf8(f.readAll()));
    }
    Q_INVOKABLE void openCode(QString name){
        const auto path=asset(name);
        if(path.isEmpty()||!path.endsWith(".java")){emit notice("No se encuentra "+name);return;}
        for(auto exe:{"code","code-oss","codium"})
            if(!QStandardPaths::findExecutable(exe).isEmpty()&&QProcess::startDetached(exe,{"--reuse-window",path}))return;
        if(QProcess::execute("flatpak",{"info","--show-location","com.visualstudio.code"})==0
           &&QProcess::startDetached("flatpak",{"run","com.visualstudio.code","--reuse-window",path}))return;
        emit notice("No se encontró VS Code · usa Editar en Glados");
    }
    Q_INVOKABLE bool store(QString name,QString data,bool folder,bool replace){
        if(current.isEmpty()||name.isEmpty()||name.contains("..")||name.startsWith("/"))return false;
        auto base=QFileInfo(current).canonicalPath();
        QFileInfo dest(base+"/"+name);
        auto parent=dest.dir().canonicalPath();
        if((parent!=base&&!parent.startsWith(base+"/"))||dest.isSymLink()||dest.absoluteFilePath()==current)return false;
        if(!replace&&dest.exists()){emit notice("Ese nombre ya existe");return false;}
        if(folder)return QDir().mkdir(dest.filePath());
        if(!QStringList{"java","txt","json","csv","srt","vtt"}.contains(dest.suffix().toLower()))return false;
        return write(dest.filePath(),data.toUtf8());
    }
    Q_INVOKABLE void importFiles(){
        if(current.isEmpty())return;
        for(auto src:QFileDialog::getOpenFileNames(nullptr,"Importar recursos",{},"Recursos (*.java *.csv *.vtt *.srt *.flac *.txt *.json *.png *.jpg *.jpeg *.webp *.glb *.wav *.ogg *.mp3)")){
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
    Q_INVOKABLE QString importTexture(bool hdr){
        if(current.isEmpty())return {};
        auto base=QFileInfo(current).canonicalPath();
        auto src=QFileDialog::getOpenFileName(nullptr,hdr?"Entorno panorámico HDR":"Mapa de material",base,
            hdr?"Radiance (*.hdr *.HDR)":"Texturas (*.png *.jpg *.jpeg *.webp)");
        if(src.isEmpty())return {};
        auto relative=QDir(base).relativeFilePath(src);
        if(!relative.startsWith("../")&&!asset(relative).isEmpty())return relative;
        auto dir=base+"/texturas";
        const auto name="texturas/"+uid()+"."+QFileInfo(src).suffix().toLower();
        if(QFileInfo(dir).isSymLink()||!QDir().mkpath(dir)||!QFile::copy(src,base+"/"+name)){
            emit notice("No se pudo copiar la textura");return {};
        }
        return name;
    }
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
        QStringList sources;
        for(auto v:scene["objetos"].toList()){
            auto o=v.toMap();
            for(auto name:javaFiles(o)){
                if(o["scriptsPausados"].toStringList().contains(name))continue;
                auto path=asset(name);
                if(!path.endsWith(".java")){emit notice("Script ausente: "+name);return false;}
                if(!sources.contains(path))sources<<path;
            }
        }
        JavaSession pack;
        pack.report=java.report;
        if(!pack.package(sources,folder+"/native"))return false;
        auto lib=qApp->applicationDirPath()+"/native/";
        if(QFile::exists(lib+"libassimp.so.6")){
            if(!QFile::copy(lib+"libassimp.so.6",folder+"/native/libassimp.so.6")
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
        java.stop();firstFrame.clear();
        bodies.clear();offsets.clear();dynamic.clear();colliders.clear();actorBoxes.clear();playerIndex=-1;reiniciar();
    }
    QVector3D actorPosition() const {return QVector3D(posX(),posY(),posZ())-playerBody.feet;}
    void placeActor(QVector3D p){
        p+=playerBody.feet;
        colocar(p.x(),p.y(),p.z());
    }
    Q_INVOKABLE void respawn(QVariantMap o){placeActor({o["x"].toFloat(),o["y"].toFloat(),o["z"].toFloat()});}
    Q_INVOKABLE void setPlayer(int index,QVector3D position){
        // El controlador sustituye al cuerpo del actor activo. Al cambiar,
        // devolver el anterior al mundo en su última posición.
        if(colliders.contains(playerIndex)){
            moveCollider(playerIndex,actorPosition());
            mostrarCuerpo(colliders[playerIndex],true);
        }
        playerIndex=index;
        playerBody=actorBoxes.value(index,defaults);
        if(colliders.contains(index))mostrarCuerpo(colliders[index],false);
        const auto size=playerBody.size;
        if(playerBody.custom)cajaPersonaje(size.x(),size.y(),size.z(),stepHeight);
        else capsula(size.x()/2,size.y(),stepHeight);
        personajeCapas(playerBody.layer,playerBody.mask);
        placeActor(position);
    }
    Q_INVOKABLE float cameraDistance(QVector3D target,QVector3D delta,QQuaternion rotation,QVariantMap box){
        auto vec=[](QVariant v){
            auto a=v.toList();
            return QVector3D(a.value(0).toFloat(),a.value(1).toFloat(),a.value(2).toFloat());
        };
        const float distance=delta.length();
        auto center=target+rotation.rotatedVector(vec(box["pos"]));
        auto axes=rotation*QQuaternion::fromEulerAngles(vec(box["rot"])*57.29578f);
        QVector3D half;
        int i=0;
        for(auto key:{"ancho","alto","fondo"}){
            QVector3D axis;
            axis[i++]=std::max(.001f,box.value(key,.25).toFloat())*.5f;
            axis=axes.rotatedVector(axis);
            for(int j=0;j<3;j++)half[j]+=std::abs(axis[j]);
        }
        float t=barrerCamara(center.x(),center.y(),center.z(),delta.x(),delta.y(),delta.z(),
            half.x(),half.y(),half.z(),1<<(std::clamp(box.value("capa",1).toInt(),1,16)-1),box.value("mascara",65535).toInt(),-1);
        return t>=1?distance:std::max(.001f,distance*t-.025f);
    }
    Q_INVOKABLE void jump(float power){impulso(power);}
    Q_INVOKABLE float cast(QVector3D from,QVector3D to,QVector3D half,int ignore){
        auto d=to-from;
        return barrerCamara(from.x(),from.y(),from.z(),d.x(),d.y(),d.z(),half.x(),half.y(),half.z(),65535,65535,colliders.value(ignore,-1));
    }
    Q_INVOKABLE QObject *socket(QObject *node,QString name){
        if(!node||name.isEmpty())return node;
        return node->findChild<QObject*>(name);
    }
    Q_INVOKABLE void moveCollider(int index,QVector3D p){
        if(!colliders.contains(index))return;
        int id=colliders[index];p+=offsets.value(id);moverCuerpo(id,p.x(),p.y(),p.z());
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
        QStringList sources;
        bool legacy=false;
        for(auto v:scene["objetos"].toList()){
            auto o=v.toMap();
            legacy|=!o["codigoNativo"].toString().isEmpty()||o.contains("controlJS")||o.contains("comportamientoJS");
            for(auto s:o["scripts"].toStringList())legacy|=s.endsWith(".js");
            for(auto s:javaFiles(o)){
                if(o["scriptsPausados"].toStringList().contains(s))continue;
                auto path=asset(s);
                if(!path.endsWith(".java")){emit notice("Falta el componente Java: "+s);return false;}
                if(!sources.contains(path))sources<<path;
            }
        }
        if(legacy)emit notice("Scripts JS antiguos desactivados. Migra los componentes a Java 25.");
        const auto app=qApp->applicationDirPath();
        if(!java.start(sources,game&&current==app+"/proyecto.json"?app+"/native":QString()))return false;
        auto objects=scene["objetos"].toList();
        for(auto &value:objects){
            auto o=value.toMap(),attributes=o["atributos"].toMap();
            for(auto path:javaFiles(o)){
                auto props=schema(path);
                props.insert(attributes.value(path).toMap());
                attributes[path]=props;
            }
            o["atributos"]=attributes;value=o;
        }
        firstFrame=java.call("init",{{"objetos",objects}},10000);
        if(firstFrame.isEmpty()){stop();return false;}
        auto settings=scene["mundo"].toMap();
        mundo(settings.value("gravedad",-20).toFloat(),settings.value("salto",7).toFloat());
        float width=2*settings.value("radio",.35).toFloat();
        stepHeight=settings.value("escalon",.45).toFloat();
        defaults={{width,settings.value("altoCuerpo",2).toFloat(),width},{0,-1,0},
            1<<(std::clamp(settings.value("capa",1).toInt(),1,16)-1),settings.value("mascara",0xffff).toInt(),false};
        setPlayer(-1,{0,1,0});

        int i=-1;
        for(auto v:scene["objetos"].toList()){
            ++i;
            auto o=v.toMap();
            if(!o.value("activo",true).toBool())continue;
            auto type=o["tipo"].toString();
            float x=o["x"].toFloat(),y=o["y"].toFloat(),z=o["z"].toFloat();
            const auto col=o["colision"].toMap();
            bool actor=type=="jugador"||type=="enemigo"||type=="npc";
            bool actorBox=actor&&col["forma"]=="caja"&&!col["trigger"].toBool();
            bool solido=col.value("solido",o.value("solido",!actor)).toBool();
            bool dyn=!actorBox&&col.value("dinamico",o["dinamico"]).toBool();
            if(type!="camara"&&(type!="jugador"||actorBox)&&(actorBox||o["forma"]!="vacio")&&col.value("activa",true).toBool()
                    &&(solido||dyn||col["trigger"].toBool())){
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
                auto vector=[](QVariant v){auto a=v.toList();return QVector3D(a.value(0).toFloat(),a.value(1).toFloat(),a.value(2).toFloat());};
                auto rotation=QQuaternion::fromEulerAngles(vector(o["rot"])*57.2957795f);
                auto orientation=rotation*QQuaternion::fromEulerAngles(vector(col["rot"])*57.2957795f);
                auto angles=orientation.toEulerAngles()/57.2957795f;
                bool exact=o["colision"].toString()=="malla"||(!o["modelo"].toString().isEmpty()&&o.value("pieza",-1).toInt()<0);
                auto shapeName=col.value("forma",exact?"malla":"caja").toString();
                int shape=shapeName=="esfera"?1:shapeName=="cilindro"?2:shapeName=="cono"?3:shapeName=="malla"?4:0;
                auto offset=shape==4?QVector3D():rotation.rotatedVector(vector(col["pos"]));
                offsets[id]=offset;
                int layer=col.contains("capa")?1<<(std::clamp(col["capa"].toInt(),1,16)-1):(actorBox?defaults.layer:1);
                int mask=col.value("mascara",actorBox?defaults.mask:0xffff).toInt();
                if(actorBox){
                    // El controlador se mantiene vertical. Proyectar los tres
                    // semiejes en el mundo conserva centro, ancho y fondo.
                    QVector3D size;
                    const QString keys[]={"ancho","alto","fondo"};
                    for(int axis=0;axis<3;++axis){
                        QVector3D v;
                        v[axis]=std::max(.001f,col.value(keys[axis],o.value(keys[axis],1)).toFloat());
                        v=orientation.rotatedVector(v);
                        for(int k=0;k<3;++k)size[k]+=std::abs(v[k]);
                    }
                    actorBoxes[i]={size,offset-QVector3D(0,size.y()/2,0),layer,mask,true};
                }
                cuerpoOpciones(id,layer,mask,
                    col.value("trigger",false).toBool(),col.value("visible",true).toBool(),
                    offset.x(),offset.y(),offset.z(),angles.x(),-angles.y(),angles.z(),shape);
                auto vel=col["velocidad"].toList();
                if(vel.size()==3)lanzar(id,vel[0].toFloat(),vel[1].toFloat(),vel[2].toFloat());
                if(dyn)dynamic[i]=id;
                bool tilted=!actorBox&&shape==0&&(std::abs(angles.x())>.00001f||std::abs(angles.z())>.00001f);
                if(!dyn&&(shape==4||tilted)){
                    QVector<float> mesh;
                    auto spec=o;
                    if(tilted){
                        spec["modelo"]=QString();spec.remove("pieza");spec["forma"]="caja";
                        spec["x"]=x+offset.x();spec["y"]=y+offset.y();spec["z"]=z+offset.z();
                        spec["rot"]=QVariantList{angles.x(),angles.y(),angles.z()};
                        for(auto k:{"ancho","alto","fondo"})spec[k]=col.value(k,o.value(k,1));
                    }
                    bool ok=geometry(spec,tilted?QString():renderAsset(o),[&](auto a,auto b,auto c,QColor){
                        if(mesh.size()<=36000000)for(auto p:{a,b,c})mesh<<p.x()<<p.y()<<p.z();
                    });
                    int count=(mesh.size()/9+63)/64*64;
                    auto dst=ok&&count?mallaIni(id,count):nullptr;
                    if(dst){
                        std::copy(mesh.begin(),mesh.end(),dst);
                        for(int j=mesh.size();j<count*9;j++)dst[j]=dst[j-9];
                        mallaFin(id);
                        offsets[id]=QVector3D(cx(id)-x,cy(id)-y,cz(id)-z);
                    }else{
                        emit notice("No se pudo crear la colisión de "+o["nombre"].toString()+". Revisa la malla o selecciona Caja.");
                        stop();return false;
                    }
                }
                colliders[i]=id;
            }
        }
        return true;
    }
    Q_INVOKABLE QVariantMap control(int i,QVariantMap input,double dt){
        input["index"]=i;input["dt"]=dt;return java.call("input",input);
    }
    Q_INVOKABLE QVariantMap behavior(int i,QVariantMap state,double dt){
        return java.call("behavior",{{"index",i},{"state",state},{"dt",dt}});
    }
    Q_INVOKABLE QVariantMap session(QString op,QVariantMap data){
        if(op=="start")return std::exchange(firstFrame,{});
        if(op=="load"){
            QFile f(savePath());
            if(!f.open(QIODevice::ReadOnly)){emit notice("No hay partida guardada");return {};}
            auto saved=QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
            if(saved["version"]!=1){emit notice("Partida incompatible");return {};}
            auto result=java.call("restore",saved);
            result["world"]=saved["world"];return result;
        }
        if(op=="save"){
            auto path=savePath();
            auto snapshot=java.call("snapshot");
            if(path.isEmpty()||snapshot.isEmpty()){emit notice("Guarda el proyecto antes de guardar una partida");return {};}
            snapshot["world"]=data;snapshot["version"]=1;
            bool ok=QDir().mkpath(QFileInfo(path).path())&&write(path,QJsonDocument::fromVariant(snapshot).toJson());
            emit notice(ok?"Partida guardada":"Error al guardar la partida");return {{"ok",ok}};
        }
        return java.call(op,data);
    }
    Q_INVOKABLE void bodyActive(int index,bool active){
        if(colliders.contains(index)&&index!=playerIndex)mostrarCuerpo(colliders[index],active);
    }
    Q_INVOKABLE void impulse(int index,QVector3D v){
        if(dynamic.contains(index))lanzar(dynamic[index],v.x(),v.y(),v.z());
    }
    Q_INVOKABLE QVariantList tick(double dt,double vx,double vz,bool jump,QVariantMap actions,QVariantMap prev){
        if(!std::isfinite(vx+vz+dt))return {};
        paso(std::clamp(vx,-100.,100.),std::clamp(vz,-100.,100.),jump,dt);
        QVariantList out;
        const auto actor=actorPosition();
        out<<QVariant(QVariantList{-1,actor.x(),actor.y(),actor.z()});
        for(auto it=dynamic.begin();it!=dynamic.end();++it)
            out<<QVariant(QVariantList{it.key(),cx(it.value())-offsets.value(it.value()).x(),cy(it.value())-offsets.value(it.value()).y(),cz(it.value())-offsets.value(it.value()).z()});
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
    if(args.size()==5&&args[1]=="--test-motion"){
        QObject::connect(&motor,&Motor::notice,[](QString text){qWarning()<<text;});
        motor.open(args[2]);
        const auto result=motor.addMotion(args[3],args[4]);
        if(result.isEmpty())return 33;
        qInfo().noquote()<<result;
        return 0;
    }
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
    // Sincronización de Qt Quick: el hilo GUI está bloqueado durante la lectura.
    QObject::connect(window,&QQuickWindow::beforeSynchronizing,window,[window]{
        using namespace std::chrono;
        static steady_clock::time_point next;
        int fps=window->property("gameFps").toInt();
        if(fps<=0){next={};return;}
        auto period=nanoseconds(1000000000/std::clamp(fps,15,240));
        auto now=steady_clock::now();
        if(next>now)std::this_thread::sleep_until(next);
        next=(now>next+period?now:next)+period;
    },Qt::DirectConnection);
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
    if(args.contains("--ui-test")&&args.contains("--drag-test"))QTimer::singleShot(2100,window,[window]{
        std::function<QQuickItem*(QQuickItem*)> find=[&](QQuickItem *item)->QQuickItem*{
            if(item->objectName()=="boxTop")return item;
            for(auto child:item->childItems())if(auto hit=find(child))return hit;
            return nullptr;
        };
        auto face=find(window->contentItem());
        if(!face||!face->isVisible()){QCoreApplication::exit(24);return;}
        auto point=face->mapToScene({9,9});
        auto send=[&](QEvent::Type type,Qt::MouseButton button,Qt::MouseButtons buttons){
            QMouseEvent event(type,point,window->mapToGlobal(point.toPoint()),button,buttons,Qt::NoModifier);
            QCoreApplication::sendEvent(window,&event);
        };
        send(QEvent::MouseButtonPress,Qt::LeftButton,Qt::LeftButton);
        point.ry()-=25;
        send(QEvent::MouseMove,Qt::NoButton,Qt::LeftButton);
        send(QEvent::MouseButtonRelease,Qt::LeftButton,Qt::NoButton);
        QMetaObject::invokeMethod(window,"checkDrag");
    });
    if(args.contains("--ui-test")&&!args.contains("--garage"))QTimer::singleShot(3200,window,[window]{
        if(!window->grabWindow().save(qEnvironmentVariable("GLADOS_CAPTURE")))QCoreApplication::exit(12);
        else QCoreApplication::quit();
    });
    return app.exec();
}
#include "main.moc"
