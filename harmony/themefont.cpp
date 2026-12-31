#include <QtWidgets/QtWidgets>
#include <QtGui/private/qfont_p.h>
#include <QtGui/private/qfontengine_p.h>
#include <QtGui/private/qtextengine_p.h>
#ifdef CAM_OHOS
#include <native_drawing/drawing_bitmap.h>
#include <native_drawing/drawing_canvas.h>
#include <native_drawing/drawing_font_collection.h>
#include <native_drawing/drawing_text_typography.h>
#endif

namespace {
#ifdef CAM_MOBILE_TEST
QSet<uint> drawn;
#endif
// Keep Qt's line metrics and shaping for other scripts. For Han, the global
// ArkUI font collection can draw the active theme even without a font file.
QImage mask(char32_t ch, int size, bool bold, bool italic, double *advance = nullptr) {
    const int pad = qMax(2, size / 4);
    const QString text = QString::fromUcs4(&ch, 1);
    QImage surface(size + pad * 2, size + pad * 2, QImage::Format_RGBA8888_Premultiplied);
    if (surface.isNull()) return {};
    surface.fill(Qt::transparent);
#ifdef CAM_OHOS
    auto fonts = OH_Drawing_GetFontCollectionGlobalInstance();
    if (!fonts) return {};
    OH_Drawing_Image_Info info{surface.width(), surface.height(), COLOR_FORMAT_RGBA_8888, ALPHA_FORMAT_PREMUL};
    auto bitmap = OH_Drawing_BitmapCreateFromPixels(&info, surface.bits(), surface.bytesPerLine());
    if (!bitmap) return {};
    auto canvas = OH_Drawing_CanvasCreate();
    auto paragraph = OH_Drawing_CreateTypographyStyle();
    auto style = OH_Drawing_CreateTextStyle();
    if (canvas && paragraph && style) {
        OH_Drawing_CanvasBind(canvas, bitmap);
        OH_Drawing_SetTextStyleFontSize(style, size);
        OH_Drawing_SetTextStyleColor(style, 0xffffffff);
        // Many theme packs only have a regular face. Apply emphasis to its
        // glyph below so the system cannot substitute a different family.
        if (auto builder = OH_Drawing_CreateTypographyHandler(paragraph, fonts)) {
            OH_Drawing_TypographyHandlerPushTextStyle(builder, style);
            OH_Drawing_TypographyHandlerAddText(builder, text.toUtf8().constData());
            OH_Drawing_TypographyHandlerPopTextStyle(builder);
            if (auto layout = OH_Drawing_CreateTypography(builder)) {
                OH_Drawing_TypographyLayout(layout, size * 3);
                if (advance) *advance = OH_Drawing_TypographyGetMaxIntrinsicWidth(layout);
                const auto baseline = OH_Drawing_TypographyGetAlphabeticBaseline(layout);
                if (!advance) OH_Drawing_TypographyPaint(layout, canvas, pad, pad + qRound(size * .88) - baseline);
                OH_Drawing_DestroyTypography(layout);
            }
            OH_Drawing_DestroyTypographyHandler(builder);
        }
    }
    if (style) OH_Drawing_DestroyTextStyle(style);
    if (paragraph) OH_Drawing_DestroyTypographyStyle(paragraph);
    if (canvas) OH_Drawing_CanvasDestroy(canvas);
    OH_Drawing_BitmapDestroy(bitmap);
#else
    // A distinctive test glyph makes it possible to check the raster path on Windows.
    drawn.insert(ch);
    if (advance) *advance = ch < 128 ? size * .5 : size;
    QPainter painter(&surface);
    painter.fillRect(pad, pad, size, size, Qt::white);
    painter.end();
#endif
    if (advance) return {};
    if (bold || italic) {
        QImage styled(surface.size(), surface.format());
        if (styled.isNull()) return {};
        styled.fill(Qt::transparent);
        QPainter draw(&styled);
        draw.setRenderHint(QPainter::SmoothPixmapTransform);
        if (italic) {
            draw.translate(.09 * surface.height(), 0);
            draw.shear(-.18, 0);
        }
        draw.drawImage(0, 0, surface);
        if (bold) {
            const int stroke = qMax(1, qRound(size / 32.));
            for (int x = 1; x <= stroke; ++x) draw.drawImage(x, 0, surface);
        }
        draw.end();
        surface = std::move(styled);
    }
    return surface.convertToFormat(QImage::Format_Alpha8);
}

int generation = 1;

class HanEngine final : public QFontEngine {
    QFixed up, down, gap;
    int px;
    mutable QHash<glyph_t, QFixed> widths;
    QFixed advanceFor(glyph_t ch) const {
        if (QChar::script(ch) == QChar::Script_Han) return px;
        auto it = widths.constFind(ch);
        if (it != widths.cend()) return it.value();
        // Measure at a common scale so layout is independent of device pixel ratio.
        double width = 0;
        mask(ch, 64, false, false, &width);
        if (width <= 0 && ch >= 32 && ch < 127) width = ch == ' ' ? 16 : 32;
        auto value = QFixed::fromReal(px * width / 64.);
        widths.insert(ch, value);
        return value;
    }
    QImage raster(glyph_t glyph, int pixels) {
        if (pixels < 1 || pixels > 4096) return {};
        bool bold = fontDef.weight >= QFont::DemiBold;
        bool italic = fontDef.style != QFont::StyleNormal;
        const auto key = (quint64(pixels) << 24) | (quint64(bold) << 23) | (quint64(italic) << 22) | glyph;
        // Bound memory across all font sizes. Qt also caches raster glyphs per paint device.
        static thread_local QCache<quint64, QImage> cache(4 * 1024 * 1024);
        static thread_local int cachedGeneration = 0;
        if (cachedGeneration != generation) {
            cache.clear();
            cachedGeneration = generation;
        }
        if (auto hit = cache.object(key)) return *hit;
        auto image = mask(glyph, pixels, bold, italic);
        if (!image.isNull()) cache.insert(key, new QImage(image), image.sizeInBytes());
        return image;
    }
public:
    const int revision = generation;
    explicit HanEngine(QFontEngine *original, const QFont &font)
        : QFontEngine(Proxy), up(original->ascent()), down(original->descent()),
          gap(original->leading()), px(qMax(1, QFontInfo(font).pixelSize())) {
        fontDef = original->fontDef;
        fontDef.pixelSize = px;
        fontDef.weight = font.weight();
        fontDef.style = font.style();
        glyphFormat = Format_A8;
    }
    QFixed emSquareSize() const override { return 1000; }
    QFixed ascent() const override { return up; }
    QFixed descent() const override { return down; }
    QFixed leading() const override { return gap; }
    QFixed capHeight() const override { return up; }
    qreal maxCharWidth() const override { return px; }
    glyph_t glyphIndex(uint ch) const override { return ch <= 0x10ffff ? ch : 0; }
    int glyphCount() const override { return 0x110000; }
    int stringToCMap(const QChar *str, int len, QGlyphLayout *out, int *count, ShaperFlags flags) const override {
        if (*count < len) { *count = len; return -1; }
        int n = 0;
        for (int i = 0; i < len; ++i) {
            uint ch = str[i].unicode();
            if (str[i].isHighSurrogate() && i+1 < len && str[i+1].isLowSurrogate()) {
                ch = QChar::surrogateToUcs4(str[i], str[i+1]);
                ++i;
            }
            out->glyphs[n] = glyphIndex(ch);
            if (!(flags & GlyphIndicesOnly)) out->advances[n] = advanceFor(out->glyphs[n]);
            ++n;
        }
        *count = n;
        return n;
    }
    void recalcAdvances(QGlyphLayout *out, ShaperFlags) const override {
        for (int i = 0; i < out->numGlyphs; ++i) out->advances[i] = advanceFor(out->glyphs[i]);
    }
    glyph_metrics_t metrics(glyph_t ch, int size) {
        int pad = qMax(2, size / 4);
        return {-pad, -pad - qRound(size * .88), size + 2*pad, size + 2*pad, advanceFor(ch) * size / px, 0};
    }
    glyph_metrics_t boundingBox(glyph_t ch) override { return metrics(ch, px); }
    glyph_metrics_t alphaMapBoundingBox(glyph_t ch, const QFixedPoint &pos,
                                       const QTransform &t, GlyphFormat format) override {
        if (t.type() <= QTransform::TxScale && t.m11() > 0 && qFuzzyCompare(t.m11(), t.m22()))
            return metrics(ch, qRound(px * t.m11()));
        return QFontEngine::alphaMapBoundingBox(ch, pos, t, format);
    }
    QImage alphaMapForGlyph(glyph_t ch) override {
        return raster(ch, px);
    }
    QImage alphaMapForGlyph(glyph_t ch, const QFixedPoint &) override { return alphaMapForGlyph(ch); }
    QImage alphaMapForGlyph(glyph_t ch, const QFixedPoint &, const QTransform &t) override {
        if (t.type() <= QTransform::TxScale && t.m11() > 0 && qFuzzyCompare(t.m11(), t.m22()))
            return raster(ch, qRound(px * t.m11()));
        return alphaMapForGlyph(ch).transformed(t, Qt::SmoothTransformation);
    }
    QImage alphaMapForGlyph(glyph_t ch, const QTransform &t) override {
        return alphaMapForGlyph(ch, QFixedPoint(), t);
    }
};

// This adapter is isolated to the phone build and the GUI thread. A cache
// entry owns one reference per script, including when two scripts share a face.
void installScript(const QFont &font, QChar::Script script) {
    auto data = QFontPrivate::get(font);
    auto original = data->engineForScript(script);
    if (!original || !data->engineData || !original->ref.loadRelaxed()) return;
    if (original->type() == QFontEngine::Proxy) {
        auto own = dynamic_cast<HanEngine *>(original);
        if (!own || own->revision == generation) return;
    }
    auto &slot = data->engineData->engines[script];
    if (slot != original) return;
    auto engine = new HanEngine(original, font);
    engine->ref.ref();
    slot = engine;
    if (!original->ref.deref()) delete original;
}

void install(const QFont &font) {
    for (auto script : {QChar::Script_Han, QChar::Script_Common, QChar::Script_Latin})
        installScript(font, script);
}

class ThemeFilter final : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject *object, QEvent *event) override {
        if (event->type() == QEvent::Polish || event->type() == QEvent::FontChange ||
            event->type() == QEvent::Show || event->type() == QEvent::Paint) {
            if (auto widget = qobject_cast<QWidget *>(object)) {
                auto font = widget->font();
                install(font);
                if (qobject_cast<QTabBar *>(widget) || qobject_cast<QAbstractButton *>(widget)) {
                    font.setBold(!font.bold());
                    install(font);
                }
            }
        }
        return false;
    }
};
}

void prepareHanFont(const QFont &font) { install(font); }

bool refreshHanFont() {
    static QImage previous;
    const auto current = mask(U'茶', 48, false, false);
    if (current.isNull() || current == previous) return false;
    if (!std::any_of(current.constBits(), current.constBits() + current.sizeInBytes(),
                     [](uchar alpha) { return alpha > 0; })) return false;
    if (previous.isNull()) qApp->installEventFilter(new ThemeFilter(qApp));
    previous = current;
    ++generation;
    install(qApp->font());
    for (auto widget : QApplication::allWidgets()) {
        install(widget->font());
        widget->update();
    }
    qInfo() << "camelliaMd: native Han rendering active, generation" << generation;
    return true;
}

#ifdef CAM_MOBILE_TEST
bool drewHan(uint ch) { return drawn.contains(ch); }
bool testThemeFont() {
    if (!refreshHanFont() || refreshHanFont()) return false;
    QFont font = QApplication::font();
    font.setPixelSize(29);
    install(font);
    QFontMetricsF fm(font);
    const auto digits = fm.horizontalAdvance("1234567");
    if (qAbs(digits / 7 - 14.5) > .51 ||
        qAbs(fm.horizontalAdvance(QStringLiteral("1234567一")) - digits - 29) > .2) {
        qWarning() << "Inconsistent digit metrics" << digits << fm.horizontalAdvance(QStringLiteral("1234567一"));
        return false;
    }
    QImage sample(480, 240, QImage::Format_ARGB32_Premultiplied);
    sample.fill(Qt::transparent);
    sample.setDevicePixelRatio(3);
    QPainter p(&sample);
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(10, 50, QStringLiteral("茶花"));
    p.end();
    int pixels = 0;
    for (int y = 0; y < sample.height(); ++y)
        for (int x = 0; x < sample.width(); ++x) pixels += qAlpha(sample.pixel(x,y)) != 0;
    qInfo() << "Theme font test pixels" << pixels;
    return pixels > 14500 && pixels < 16500;
}
#endif
