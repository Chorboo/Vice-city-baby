#include <QApplication>
#include <QFileDialog>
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
#include <vulkan/vulkan.h>
#include <SDL3/SDL.h>

extern "C" {
int crear();
void quitar(int);
void config(int,float,float,float,float,float,float,int,int,float,float,float,float);
void reiniciar();
void colocar(float,float,float);
void mundo(float,float);
void capsula(float,float,float);
void paso(float,float,int,float);
float posX(); float posY(); float posZ();
float cx(int); float cy(int); float cz(int);
}

class Motor : public QObject {
    Q_OBJECT
    QString current;
    QProcess preview;
    SDL_Gamepad *pad=nullptr;
    QVector<int> bodies;
    QHash<int,int> dynamic;
    QJSEngine js;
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
    bool copyAssets(const QVariantMap &scene,QString folder) {
        QSet<QString> files;
        for(auto v:scene["objetos"].toList()){
            auto o=v.toMap();
            if(!o["modelo"].toString().isEmpty()) files.insert(o["modelo"].toString());
            for(auto s:o["scripts"].toStringList()) if(s!="scripts/controlador-jugador.js") files.insert(s);
        }
        for(auto name:files){
            auto src=asset(name), dst=QDir::cleanPath(folder+"/"+name);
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
        SDL_Init(SDL_INIT_GAMEPAD);
        connect(&preview,&QProcess::errorOccurred,this,[this]{emit notice(preview.errorString());});
        connect(&preview,&QProcess::finished,this,[this](int code){
            if(code) emit notice(QString::fromUtf8(preview.readAllStandardError()).right(250));
        });
    }
    ~Motor(){
        if(preview.state()!=QProcess::NotRunning){preview.terminate();preview.waitForFinished(1000);}
        if(pad) SDL_CloseGamepad(pad);
        SDL_Quit();
    }
    Q_INVOKABLE QString uid(){ return QUuid::createUuid().toString(QUuid::WithoutBraces); }
    Q_INVOKABLE QString path(){return current;}
    Q_INVOKABLE void clear(){current.clear();}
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
                current=QFileInfo(f).absoluteFilePath();
                return obj.toVariantMap();
            }
        }
        emit notice("No se pudo abrir "+file); return {};
    }
    Q_INVOKABLE bool save(QVariantMap data,bool as){
        QString dest=current;
        if(as||dest.isEmpty()) dest=QFileDialog::getSaveFileName(nullptr,"Guardar escena","proyecto.json","Proyecto (*.json)");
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
        auto name="modelos/"+uid()+"."+QFileInfo(src).suffix();
        auto base=QFileInfo(current).canonicalPath();
        if(!QDir().mkpath(base+"/modelos") || QFileInfo(base+"/modelos").isSymLink() || !QFile::copy(src,base+"/"+name)){
            emit notice("No se pudo importar el archivo");return {};
        }
        return name;
    }
    Q_INVOKABLE QUrl url(QString name){return QUrl::fromLocalFile(asset(name));}
    Q_INVOKABLE bool exportGame(QVariantMap scene,QString dir){
        if(dir.isEmpty())dir=QFileDialog::getExistingDirectory(nullptr,"Carpeta de destino para Juego-Glados");
        if(dir.isEmpty())return false;
        auto folder=QDir(dir).absoluteFilePath("Juego-Glados");
        if(!QDir().mkdir(folder)){emit notice("Elige otro destino: no se sobrescribe Juego-Glados.");return false;}
        if(!copyAssets(scene,folder) || !write(folder+"/proyecto.json",QJsonDocument::fromVariant(scene).toJson())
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
        for(int id:bodies)quitar(id);
        bodies.clear();dynamic.clear();scripts.clear();reiniciar();
    }
    Q_INVOKABLE bool begin(QVariantMap scene){
        stop();
        auto settings=scene["mundo"].toMap();
        mundo(settings.value("gravedad",-20).toFloat(),settings.value("salto",7).toFloat());
        capsula(settings.value("radio",.35).toFloat(),settings.value("altoCuerpo",2).toFloat(),settings.value("escalon",.45).toFloat());
        int i=-1;
        for(auto v:scene["objetos"].toList()){
            ++i;
            auto o=v.toMap();
            if(!o.value("activo",true).toBool())continue;
            auto type=o["tipo"].toString();
            float x=o["x"].toFloat(),y=o["y"].toFloat(),z=o["z"].toFloat();
            if(type=="jugador")colocar(x,y-1,z);
            else if(type!="camara" && (o.value("solido",true).toBool()||o["dinamico"].toBool())){
                int id=crear();
                if(id<0){emit notice("Máximo de cuerpos superado");stop();return false;}
                bodies<<id;
                bool dyn=o["dinamico"].toBool();
                config(id,x,y,z,o.value("ancho",1).toFloat(),o.value("alto",1).toFloat(),o.value("fondo",1).toFloat(),
                    dyn,o.value("solido",true).toBool(),o.value("gravedad",1).toFloat(),o.value("rebote",0).toFloat(),
                    o.value("friccion",4).toFloat(),o.value("masa",1).toFloat());
                if(dyn)dynamic[i]=id;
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
            auto result=s.fn.call({s.object,dt,js.toScriptValue(player),js.toScriptValue(keys),js.toScriptValue(old)});
            if(result.isError()){emit notice(result.toString());s.fn=QJSValue();continue;}
            auto o=s.object;
            out<<QVariant(QVariantList{s.index,o.property("x").toNumber(),o.property("y").toNumber(),o.property("z").toNumber(),
                o.property("rot").toVariant(),o.property("visible").toBool()});
        }
        return out;
    }
signals:
    void notice(QString text);
};

int main(int argc,char **argv){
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
    context->setContextProperty("rutaInicial",motor.startFile);
    context->setContextProperty("destinoPrueba",qEnvironmentVariable("GLADOS_TEST_DIR"));
    engine.load(QUrl("qrc:/Editor.qml"));
    if(engine.rootObjects().isEmpty())return 2;
    auto window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QObject::connect(window,&QQuickWindow::sceneGraphInitialized,window,[window]{
        auto ri=window->rendererInterface();
        auto gpu=static_cast<VkPhysicalDevice*>(ri->getResource(window,QSGRendererInterface::PhysicalDeviceResource));
        if(!gpu || ri->graphicsApi()!=QSGRendererInterface::Vulkan)qFatal("Vulkan no disponible");
        VkPhysicalDeviceProperties p{};
        vkGetPhysicalDeviceProperties(*gpu,&p);
        auto name=QString::fromUtf8(p.deviceName);
        qInfo()<<"Vulkan:"<<name;
        QMetaObject::invokeMethod(window,[window,name]{window->setProperty("gpu",name);},Qt::QueuedConnection);
    },Qt::DirectConnection);
    if(motor.test)QTimer::singleShot(15000,&app,[]{QCoreApplication::exit(5);});
    return app.exec();
}
#include "main.moc"
