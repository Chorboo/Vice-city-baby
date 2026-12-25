#pragma once
#include <QDataStream>
#include <QElapsedTimer>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

// JVM persistente durante Play. El protocolo solo admite valores, no QObject.
class JavaSession {
    QTemporaryDir temp;
    QProcess vm;
    QByteArray diagnostics;
    static constexpr int limit=64*1024*1024;
    static void send(QDataStream &s,const QVariant &v) {
        if(!v.isValid()||v.isNull()){s<<quint8(0);return;}
        switch(v.typeId()){
        case QMetaType::Bool:s<<quint8(1)<<v.toBool();break;
        case QMetaType::QString:{
            auto bytes=v.toString().toUtf8();
            s<<quint8(3)<<qint32(bytes.size());s.writeRawData(bytes.constData(),bytes.size());break;
        }
        case QMetaType::QStringList:
        case QMetaType::QVariantList:{
            auto a=v.toList();s<<quint8(4)<<qint32(a.size());
            for(auto &x:a)send(s,x);
            break;
        }
        case QMetaType::QVariantMap:{
            auto a=v.toMap();s<<quint8(5)<<qint32(a.size());
            for(auto i=a.cbegin();i!=a.cend();++i){send(s,i.key());send(s,i.value());}
            break;
        }
        default:s<<quint8(2)<<v.toDouble();
        }
    }
    static QVariant receive(QDataStream &s,int depth=0){
        if(depth>64){s.setStatus(QDataStream::ReadCorruptData);return {};}
        quint8 type=0;s>>type;
        switch(type){
        case 0:return {};
        case 1:{bool b=false;s>>b;return b;}
        case 2:{double d=0;s>>d;return d;}
        case 3:{QByteArray b;s>>b;return QString::fromUtf8(b);}
        case 4:case 5:{
            int n=0;s>>n;
            QVariantList list;QVariantMap map;
            for(int i=0;i<n&&s.status()==QDataStream::Ok;++i){
                if(type==4)list<<receive(s,depth+1);
                else {auto k=receive(s,depth+1).toString();map[k]=receive(s,depth+1);}
            }
            return type==4?QVariant(list):QVariant(map);
        }
        default:s.setStatus(QDataStream::ReadCorruptData);return {};
        }
    }
    static QString tool(const QString &name){
        for(auto home:{qEnvironmentVariable("JAVA_HOME"),QDir::homePath()+"/.local/share/Glados/jdk-25",
                       QString("/usr/lib/jvm/java-25-openjdk")})
            if(!home.isEmpty()&&QFileInfo(home+"/bin/"+name).isExecutable())return home+"/bin/"+name;
        return QStandardPaths::findExecutable(name);
    }
public:
    std::function<void(QString)> report;
    JavaSession(){
        QObject::connect(&vm,&QProcess::readyReadStandardError,&vm,[this]{
            diagnostics=(diagnostics+vm.readAllStandardError()).right(8192);
        });
    }
    ~JavaSession(){stop();}
    bool running()const{return vm.state()==QProcess::Running;}
    void stop(){
        if(running())call("stop",{},500);
        if(running()&&!vm.waitForFinished(250)){vm.kill();vm.waitForFinished();}
    }
    bool prepare(const QStringList &sources,const QString &out){
        stop();diagnostics.clear();
        const auto jar=temp.filePath("glados-api.jar");
        if(!temp.isValid()||(!QFile::exists(jar)&&!QFile::copy(":/glados-api.jar",jar))){
            report("No se pudo extraer glados-api.jar");return false;
        }
        if(tool("java").isEmpty()||(!sources.isEmpty()&&tool("javac").isEmpty())){
            report("Instala JDK 25 o posterior y configura JAVA_HOME.");return false;
        }
        if(!QDir().mkpath(out))return false;
        if(!sources.isEmpty()){
            QProcess compiler;
            compiler.setProcessChannelMode(QProcess::MergedChannels);
            compiler.start(tool("javac"),QStringList{"--release","25","-proc:none","-encoding","UTF-8","-cp",jar,"-d",out}+sources);
            if(!compiler.waitForFinished(30000)||compiler.exitStatus()!=QProcess::NormalExit||compiler.exitCode()){
                report("javac · "+QString::fromUtf8(compiler.readAll()).left(8192));return false;
            }
        }
        return true;
    }
    bool package(const QStringList &sources,const QString &folder){
        const QString out=folder+"/classes",jar=temp.filePath("glados-api.jar");
        if(!prepare(sources,out))return false;
        auto run=[this](QString name,QStringList args,QString *result=nullptr){
            QProcess job;
            job.start(tool(name),args);
            if(!job.waitForFinished(60000)||job.exitStatus()!=QProcess::NormalExit||job.exitCode()){
                report(name+" · Se necesita un JDK completo 25+. "+QString::fromUtf8(job.readAllStandardError()+job.readAllStandardOutput()).left(2000));
                return false;
            }
            if(result)*result=QString::fromUtf8(job.readAllStandardOutput()).trimmed();
            return true;
        };
        QString modules;
        return run("jdeps",{"--print-module-deps",jar,out},&modules)
            && run("jlink",{"--add-modules",modules,"--strip-debug","--no-header-files","--no-man-pages","--output",folder+"/jre"});
    }
    bool start(const QStringList &sources,QString bundle){
        const auto jar=temp.filePath("glados-api.jar");
        auto out=temp.filePath("scripts"),exe=tool("java");
        if(!bundle.isEmpty()&&QFileInfo(bundle+"/jre/bin/java").isExecutable()){
            stop();diagnostics.clear();
            exe=bundle+"/jre/bin/java";out=bundle+"/classes";
            if(!temp.isValid()||(!QFile::exists(jar)&&!QFile::copy(":/glados-api.jar",jar)))return false;
        }else{
            QDir(out).removeRecursively();
            if(!prepare(sources,out))return false;
        }
        vm.start(exe,{"-Xmx256m","-cp",jar+QDir::listSeparator()+out,"glados.Wire"});
        if(!vm.waitForStarted()){report(vm.errorString());return false;}
        return true;
    }
    QVariantMap call(QString op,QVariantMap args={},int timeout=1500){
        if(!running())return {};
        QByteArray payload;
        QDataStream out(&payload,QIODevice::WriteOnly);
        send(out,op);send(out,args);
        QDataStream wire(&vm);
        wire<<payload;
        QElapsedTimer clock;clock.start();
        auto wait=[&](int size){
            while(vm.bytesAvailable()<size){
                int left=timeout-clock.elapsed();
                if(left<=0||!vm.waitForReadyRead(left))return false;
            }
            return true;
        };
        int size=0;
        if(wait(4))wire>>size;
        if(size>0&&size<=limit&&wait(size)){
            QDataStream input(vm.read(size));
            auto result=receive(input).toMap();
            if(input.status()==QDataStream::Ok&&!result.contains("error"))return result;
            diagnostics+=result["error"].toString().toUtf8();
        }
        vm.kill();vm.waitForFinished();
        report("Java · "+op+" · tiempo agotado o respuesta inválida. "+QString::fromUtf8(diagnostics));
        return {};
    }
};
