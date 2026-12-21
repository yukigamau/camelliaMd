#include <QGuiApplication>
#include <QSvgRenderer>
#include <memory>
extern "C" char* diagram_render(const char*);
extern "C" void diagram_free(char*);
int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    std::unique_ptr<char, decltype(&diagram_free)> svg(
        diagram_render("flowchart LR\n A[开始] --> B[结束]"), diagram_free);
    if (!svg) return 1;
    QSvgRenderer renderer(QByteArray(svg.get()));
    return renderer.isValid() && !renderer.defaultSize().isEmpty() ? 0 : 2;
}
