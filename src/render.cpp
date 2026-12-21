#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <QGuiApplication>
#include <QPainter>
#include <QSvgRenderer>
#include <QDir>
#include <QFile>
#include <QBuffer>
#include <QRegularExpression>
#include <QSettings>
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#undef TRANSPARENT
#include "latex.h"
#include "platform/qt/graphic_qt.h"

extern "C" char* diagram_render(const char*);
extern "C" char* diagram_render_light(const char*);
extern "C" void diagram_free(char*);

static QImage formula(QString input,bool light=false) {
    int depth=0;
    bool escape=false;
    for(QChar c:input) {
        if(escape) {escape=false;continue;}
        if(c=='\\') escape=true;
        if(c=='{' && ++depth>48) return {};
        if(c=='}' && --depth<0) return {};
    }
    if(depth || escape || input.size()>4096) return {};
    static bool ready=false;
    if(!ready) {
        if(!QFile::exists("res/.clatexmath-res_root")) return {};
        tex::LaTeX::init("res");
        ready=true;
    }
    std::unique_ptr<tex::TeXRender> texRender(tex::LaTeX::parse(input.toStdWString(),1600,38,8,light?0xff243342:0xffffffff));
    if(!texRender) return {};
    int w=texRender->getWidth(),h=texRender->getHeight();
    if(w<1||h<1||w>4096||h>2048) return {};
    QImage out(w+12,h+12,QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing);
    tex::Graphics2D_qt g(&painter);
    texRender->draw(g,6,6);
    painter.end();
    out.setText("tex-baseline",QString::number(6+h*texRender->getBaseline()));
    return out;
}

static QImage flow(const QString& input,bool light=false) {
    if(!input.startsWith("flowchart ")&&!input.startsWith("graph ")) return {};
    std::unique_ptr<char,decltype(&diagram_free)> svg((light?diagram_render_light:diagram_render)(input.toUtf8().constData()),diagram_free);
    if(!svg) return {};
    QSvgRenderer renderer(QByteArray(svg.get()));
    auto size=renderer.defaultSize();
    if(!renderer.isValid()||size.isEmpty()||size.width()>5000||size.height()>5000) return {};
    size*=2;
    if(size.width()>2000||size.height()>1600) size.scale(2000,1600,Qt::KeepAspectRatio);
    QImage out(size,QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    renderer.render(&p);
    p.end();
    return out;
}
int main(int argc,char** argv) try {
    SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
    QGuiApplication app(argc,argv);
    QDir::setCurrent(app.applicationDirPath());
    if(app.arguments().contains("--probe")){
        int i=0;
        for(auto s:{"E=mc^2",R"(\int_0^1 x^2\,dx=\frac{1}{3})",R"(\sqrt{x^2+y^2})","flowchart LR\n A[输入] --> B[输出]"}){
            QImage im=i==3?flow(s):formula(s);
            if(i==3){
                const auto other=flow(s,true);
                if(im.isNull()||other.isNull()||im.pixelColor(0,0).alpha()||other.pixelColor(0,0).alpha()) return 19;
            }
            int ink=0;
            for(int y=0;y<im.height();++y) for(int x=0;x<im.width();++x)
                if(qAlpha(im.pixel(x,y))) ++ink;
            if(ink<50 || !im.save(QString("probe%1.png").arg(i))) return 10+i;
            ++i;
        }
        return formula("\\frac{").isNull() && flow("bad").isNull()?0:20;
    }
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
    QFile in,out;
    if(!in.open(stdin,QIODevice::ReadOnly)||!out.open(stdout,QIODevice::WriteOnly)) return 2;
    auto data=in.read(65537);
    if(data.size()>65536||data.contains('\0')) return 3;
    auto input=QString::fromUtf8(data).trimmed();
    bool light=app.arguments().contains("--light");
    auto image=app.arguments().contains("--flow")?flow(input,light):formula(input,light);
    if(image.isNull()||!image.save(&out,"PNG")) return 4;
    out.flush();
    return 0;
} catch(...) {return 5;}

