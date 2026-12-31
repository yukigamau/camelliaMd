#pragma once
#include "ui.h"
#include "picker.h"
#include "privacy.h"
#include "locale_ui.h"
#ifdef CAM_OHOS
#include <unistd.h>
extern "C" bool requestPhoto(uint32_t, void (*)(uint32_t, int));
#endif

namespace harmony {
inline bool phone() { return qApp->property("camPhone").toBool(); }

inline appearance::Styles mobileStyles(const QString &ini, bool light) {
    auto result = appearance::load(ini, light);
    if (phone()) {
        for (auto &style : result) {
            style.family.clear();
            style.fontSource = 2;
        }
    }
    return result;
}

using theme::lightMode;

inline QPalette mobilePalette(bool light, QColor accent) {
    auto colors = qApp->palette();
    for (auto role : {QPalette::Window, QPalette::Base, QPalette::Button})
        colors.setColor(role, light ? QColor("#faf9f8") : QColor("#222226"));
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        colors.setColor(role, light ? QColor("#243342") : QColor("#f5f5f5"));
    if (!accent.isValid()) accent = light ? QColor("#b03965") : QColor("#db638d");
    colors.setColor(QPalette::Highlight, accent);
    colors.setColor(QPalette::HighlightedText, Qt::white);
    colors.setColor(QPalette::Mid, light ? QColor("#82828a") : QColor("#96969f"));
    colors.setColor(QPalette::AlternateBase, light ? QColor("#f1f0f3") : QColor("#303036"));
    colors.setColor(QPalette::PlaceholderText, light ? QColor("#697480") : QColor("#bcbcc4"));
    return colors;
}

class SectionTabs final : public QTabBar {
    void paintEvent(QPaintEvent *event) override {
        QTabBar::paintEvent(event);
        QPainter painter(this);
        auto line = palette().windowText().color();
        line.setAlpha(64);
        painter.setPen(line);
        for (int i = 1; i < count(); ++i) {
            const auto tab = tabRect(i);
            const int x = isRightToLeft() ? tab.right() : tab.left();
            painter.drawLine(x, tab.top() + 11, x, tab.bottom() - 11);
        }
    }
};

class Choice final : public QComboBox {
    void paintEvent(QPaintEvent *event) override {
        QComboBox::paintEvent(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().buttonText(), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.translate(width() - 18, height() / 2);
        p.drawPolyline(QPolygonF{QPointF(-5, -2), QPointF(0, 2), QPointF(5, -2)});
    }
};

class BrightnessInput final : public QSpinBox {
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            interpretText();
            clearFocus();
            QGuiApplication::inputMethod()->hide();
            event->accept();
            return;
        }
        QSpinBox::keyPressEvent(event);
    }
};

class Settings final : public QWidget
{
    QSettings prefs;
    QTimer persist;
    bool dirty = false;
    void changed() {
        dirty = true;
        persist.start();
    }
    bool flush() {
        persist.stop();
        if (!dirty) return true;
        if (!save()) {
            QMessageBox::warning(this, uiText("设置"), uiText("保存失败"));
            return false;
        }
        dirty = false;
        return true;
    }
    QStackedWidget *pages = new QStackedWidget;
    QTabBar *sections = new SectionTabs;
    QComboBox *theme, *language, *face = nullptr, *role, *family = nullptr, *bold, *italic;
    QSpinBox *size, *brightness;
    QDoubleSpinBox *spacing;
    QLineEdit *color;
    QCheckBox *enabled;
    QMap<QString, QCheckBox *> switches;
    QString image;
    QImage pending;
    appearance::Styles styles[2];
    int selected = 0;
    bool light;

    void applyTheme(bool white) {
        auto colors = mobilePalette(white, QColor(prefs.value("view/accent").toString()));
        const auto accent = colors.highlight().color();
        setPalette(colors);
        setProperty("touchAccent", accent);
        setStyleSheet(QString(
            "QComboBox,QAbstractSpinBox,QLineEdit,QCheckBox,QTabBar{font-size:15px;}"
            "QComboBox,QAbstractSpinBox,QLineEdit{background:%1;border:1px solid %2;"
            "border-radius:7px;padding:0 8px;min-height:36px;color:%3;}"
            "QAbstractSpinBox QLineEdit{background:transparent;border:none;padding:0;min-height:0;}"
            "QCheckBox,QPushButton{min-height:40px;color:%3;}"
            "QPushButton[styleScheme=true]{background:%1;border:1px solid %2;border-radius:7px;min-height:46px;}"
            "QPushButton[styleScheme=true]:checked{background:%5;color:white;border-color:%5;}"
            "QSlider#brightnessSlider::groove:horizontal{height:5px;background:%2;border-radius:2px;}"
            "QSlider#brightnessSlider::sub-page:horizontal{background:%5;border-radius:2px;}"
            "QSlider#brightnessSlider::handle:horizontal{background:%5;width:24px;margin:-10px 0;border-radius:12px;}"
            "QComboBox::drop-down{border:none;width:30px;}"
            "QComboBox QAbstractItemView{background:%1;color:%3;selection-background-color:%5;"
            "selection-color:white;border:1px solid %2;outline:none;}"
            "QComboBox::down-arrow{image:none;} QToolButton,QLabel,QTabBar{color:%3;}"
            "QWidget#mobileSettings{background:%4;}"
            "QScrollArea,QWidget#settingsBody,QWidget#settingsViewport{background:transparent;border:none;}"
            "QTabBar::tab{background:transparent;color:%3;padding:10px 4px;border:none;"
            "border-bottom:2px solid transparent;}QTabBar::tab:selected{border-bottom-color:%5;}")
            .arg(white ? "#ffffff" : "#303036", white ? "#d5d4da" : "#49494f",
                 colors.windowText().color().name(), colors.window().color().name(), accent.name()));
        for (auto box : switches) box->setProperty("touchAccent", accent);
        update();
    }
    QFormLayout *page(const char *label) {
        sections->addTab(uiText(label));
        auto scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        auto body = new QWidget;
        auto form = new QFormLayout(body);
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setVerticalSpacing(10);
        body->setObjectName("settingsBody");
        scroll->viewport()->setObjectName("settingsViewport");
        scroll->setWidget(body);
        body->setAutoFillBackground(false);
        scroll->viewport()->setAutoFillBackground(false);
        QScroller::grabGesture(scroll->viewport(), QScroller::TouchGesture);
        pages->addWidget(scroll);
        return form;
    }
    void number(QFormLayout *form, const char *label, QAbstractSpinBox *box) {
        box->setButtonSymbols(QAbstractSpinBox::NoButtons);
        box->setFixedHeight(40);
        auto row = new QHBoxLayout;
        row->setSpacing(3);
        row->addWidget(box, 1);
        for (int step : {-1, 1}) {
            auto button = new QToolButton;
            button->setText(step < 0 ? "−" : "+");
            button->setFixedSize(40, 40);
            button->setAutoRepeat(true);
            button->setStyleSheet("QToolButton{min-width:0;min-height:0;padding:0;font-size:20px;}");
            connect(button, &QToolButton::clicked, box, [box, step] { box->stepBy(step); });
            row->addWidget(button);
        }
        form->addRow(uiText(label), row);
    }
    QComboBox *choice(QFormLayout *form, const char *label) {
        auto box = new Choice;
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        box->setMinimumContentsLength(6);
        box->setFixedHeight(40);
        form->addRow(uiText(label), box);
        return box;
    }
    QCheckBox *toggle(QFormLayout *form, const char *label, QString key, bool fallback) {
        auto box = new QCheckBox(uiText(label));
        box->setProperty("touchAccent", property("touchAccent"));
        box->setChecked(prefs.value("view/" + key, fallback).toBool());
        switches.insert(key, box);
        form->addRow(box);
        return box;
    }
    appearance::Style currentStyle() const {
        auto s = styles[light].value(selected);
        if (family) {
            s.fontSource = family->currentIndex() == 0 ? 2 : family->currentIndex() == 1 ? 1 : 0;
            s.family = s.fontSource == 0 ? family->currentText() : QString();
        }
        s.points = size->value() < 5 ? -1 : size->value();
        if (color->hasAcceptableInput()) s.color = QColor(color->text());
        auto flag = [](int i) -> std::optional<bool> {
            if (!i) return {};
            return i == 1;
        };
        s.bold = flag(bold->currentIndex());
        s.italic = flag(italic->currentIndex());
        return s;
    }
    void storeStyle() {
        styles[light][selected] = currentStyle();
    }
    QLabel *stylePreview = new QLabel;
    void updatePreview() {
        auto snapshot = styles[light];
        snapshot[selected] = currentStyle();
        auto current = appearance::resolve(snapshot, font().family()).value(selected);
        auto spec = appearance::specs[selected];
        QFont f = current.font(font());
        f.setBold(current.bold.value_or(spec.bold));
        f.setItalic(current.italic.value_or(spec.italic));
        f.setPointSizeF(qMin(40., appearance::pointSize(snapshot, selected)));
        auto ink = current.color.isValid() ? current.color :
            ::theme::ink(QColor(spec.color ? spec.color : "#ffffff"), light);
        stylePreview->setText(selected == appearance::Code ? "int main() { return 0; }" : uiText("山茶花开  Camellia 123"));
        stylePreview->setStyleSheet(QString("QLabel#stylePreview{color:%1;background:%2;border-radius:8px;padding:6px;font-size:%3pt;font-weight:%4;font-style:%5;}")
            .arg(ink.name(), light ? "#ffffff" : "#000000", QString::number(f.pointSizeF()),
                 f.bold() ? "bold" : "normal", f.italic() ? "italic" : "normal"));
        stylePreview->setFont(f);
    }
    void showStyle() {
        const auto s = styles[light].value(selected);
        if (family) {
            int src = appearance::fontSource(s, selected);
            family->setCurrentIndex(src == 2 ? 0 : src == 1 ? 1 : qMax(0, family->findText(s.family)));
            auto model = qobject_cast<QStandardItemModel *>(family->model());
            model->item(1)->setEnabled(selected != appearance::Body);
        }
        size->setValue(s.points < 5 ? 4 : qRound(s.points));
        color->setText(s.color.isValid() ? s.color.name() : QString());
        bold->setCurrentIndex(s.bold ? (*s.bold ? 1 : 2) : 0);
        italic->setCurrentIndex(s.italic ? (*s.italic ? 1 : 2) : 0);
        updatePreview();
    }
    bool save() {
        storeStyle();
        if (!pending.isNull()) {
            auto dest = QFileInfo(prefs.fileName()).dir().filePath("wallpaper.png");
            QSaveFile out(dest);
            if (!out.open(QIODevice::WriteOnly) || !pending.save(&out, "PNG") || !out.commit())
                return false;
            image = dest;
            pending = {};
            prefs.remove("view/crop");
        }
        if (image != prefs.value("view/image").toString()) prefs.remove("view/crop");
        prefs.setValue("view/image", image);
        prefs.setValue("view/brightness", brightness->value());
        prefs.setValue("view/followSystem", theme->currentIndex() == 0);
        prefs.setValue("view/light", theme->currentIndex() == 1);
        prefs.setValue("view/language", language->currentData());
        if (face && face->currentIndex() > 0) prefs.setValue("view/font", face->currentText());
        else prefs.remove("view/font");
        prefs.setValue("view/lineSpacing", spacing->value());
        for (auto it = switches.cbegin(); it != switches.cend(); ++it)
            prefs.setValue("view/" + it.key(), it.value()->isChecked());
        prefs.sync();
        return prefs.status() == QSettings::NoError && appearance::save(prefs.fileName(), false, styles[0])
               && appearance::save(prefs.fileName(), true, styles[1]);
    }
protected:
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Back || event->key() == Qt::Key_Escape) {
            goBack();
            return;
        }
        QWidget::keyPressEvent(event);
    }
public:
    std::function<void()> onBack;
    void goBack() {
        if (auto popup = QApplication::activePopupWidget()) {
            popup->close();
            return;
        }
        if (!isVisible() || QApplication::activeModalWidget()) return;
        auto input = QGuiApplication::inputMethod();
        input->commit();
        if (!flush()) return;
        input->hide();
        if (onBack) onBack();
        else hide();
    }
    Settings(QWidget *parent, const QString &ini, std::function<void()> refreshParent = {},
             QImage currentBackground = {})
        : QWidget(parent), prefs(ini, QSettings::IniFormat), light(lightMode(prefs)) {
        setWindowTitle(uiText("设置"));
        setAttribute(Qt::WA_StyledBackground);
        setFocusPolicy(Qt::StrongFocus);
        setGeometry(parent->rect());
        setObjectName("mobileSettings");
        applyTheme(light);
        const auto fonts = phone() ? QStringList{} : QFontDatabase::families();
        setupNavigation();
        setupGeneral(fonts);
        setupBackground(currentBackground);
        auto scheme = setupComponents(fonts);
        bindTheme(scheme, refreshParent);
        bindPersistence();
    }
private:
    void setupNavigation() {
        auto root = new QVBoxLayout(this);
        sections->setFocusPolicy(Qt::NoFocus);
        sections->setExpanding(true);
        sections->setElideMode(Qt::ElideRight);
        sections->setDrawBase(false);
        auto header = new QHBoxLayout;
        auto back = new QToolButton;
        back->setText("‹");
        back->setAccessibleName(uiText("返回"));
        back->setStyleSheet("QToolButton{font-size:24px;}");
        connect(back, &QToolButton::clicked, this, &Settings::goBack);
        header->addWidget(back);
        header->addWidget(sections, 1);
        root->addLayout(header);
        root->addWidget(pages, 1);
        connect(sections, &QTabBar::currentChanged, pages, &QStackedWidget::setCurrentIndex);
    }

    void setupGeneral(const QStringList &fonts) {
        auto general = page("常规");
        language = choice(general, "语言");
        language->addItem(uiText("跟随设备"), "");
        language->addItem("简体中文", "zh_CN");
        language->addItem("繁體中文", "zh_TW");
        language->addItem("English", "en");
        language->addItem("日本語", "ja");
        language->setCurrentIndex(qMax(0, language->findData(prefs.value("view/language"))));
        auto restart = new QLabel(uiText("重启后生效"));
        restart->setStyleSheet("font-size:12px;font-weight:normal;");
        general->addRow("", restart);
        theme = choice(general, "主题");
        theme->setObjectName("theme");
        theme->addItems({uiText("跟随系统"), uiText("浅色"), uiText("深色")});
        theme->setCurrentIndex(::theme::followsSystem(prefs) ? 0 : light ? 1 : 2);
        if (!phone()) {
            face = choice(general, "界面字体");
            face->setObjectName("deviceFont");
            face->addItem(uiText("设备默认字体"));
            face->addItems(fonts);
            face->setCurrentIndex(qMax(0, face->findText(prefs.value("view/font").toString())));
        }
        spacing = new QDoubleSpinBox;
        spacing->setRange(1, 3);
        spacing->setSingleStep(0.1);
        spacing->setValue(prefs.value("view/lineSpacing", 1.).toDouble());
        number(general, "行间距(通用)", spacing);
        toggle(general, "显示换行标记", "showBreaks", true);
        toggle(general, "双换行", "doubleBreak", true);
        toggle(general, "首行缩进", "firstIndent", false);
        toggle(general, "Tab", "literalTab", true);
        toggle(general, "直接打开上次位置", "resume", true);

        auto privacy = new QPushButton(privacyTitle());
        privacy->setObjectName("privacyPolicy");
        privacy->setCheckable(true);
        auto text = new QLabel;
        text->setObjectName("privacyText");
        text->setWordWrap(true);
        text->setTextFormat(Qt::PlainText);
        text->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        text->hide();
        connect(privacy, &QPushButton::toggled, text, [text](bool visible) {
            if (visible && text->text().isEmpty()) text->setText(privacyText());
            text->setVisible(visible);
        });
        general->addRow(privacy);
        general->addRow(text);
    }

    void setupBackground(const QImage &currentBackground) {
        auto bg = page("背景图片");
        image = prefs.value("view/image").toString();
        enabled = toggle(bg, "启用背景图片", "imageEnabled", true);
        auto pick = new QPushButton(uiText("选择背景图片"));
        auto clear = new QPushButton(uiText("移除"));
        pick->setObjectName("pickBackground");
        pick->setAutoDefault(false);
        clear->setAutoDefault(false);
        brightness = new BrightnessInput;
        brightness->setObjectName("brightness");
        brightness->setRange(-100, 100);
        brightness->setValue(prefs.value("view/brightness", 0).toInt());
        auto slider = new QSlider(Qt::Horizontal);
        slider->setObjectName("brightnessSlider");
        slider->setAccessibleName(uiText("背景明暗"));
        slider->setMinimumHeight(48);
        slider->setRange(brightness->minimum(), brightness->maximum());
        slider->setValue(brightness->value());
        connect(slider, &QSlider::valueChanged, brightness, &QSpinBox::setValue);
        connect(brightness, &QSpinBox::valueChanged, slider, &QSlider::setValue);
        connect(brightness, &QSpinBox::editingFinished, this, [this] { flush(); });
        auto sample = new QLabel;
        sample->setAlignment(Qt::AlignCenter);
        auto paintSample = [sample](int amount) {
            auto pix = sample->property("original").value<QPixmap>();
            if (pix.isNull()) return;
            QPainter painter(&pix);
            int value = amount < 0 ? 0 : 255;
            painter.fillRect(pix.rect(), QColor(value, value, value, qRound(qAbs(amount) * 2.55)));
            painter.end();
            sample->setPixmap(pix);
        };
        connect(slider, &QSlider::valueChanged, sample, paintSample);
        auto showSample = [sample, slider, paintSample](const QImage &img) {
            auto scale = sample->devicePixelRatioF();
            auto pix = QPixmap::fromImage(img.scaled(QSize(240, 144) * scale, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            pix.setDevicePixelRatio(scale);
            sample->setProperty("original", pix);
            paintSample(slider->value());
        };
        // Opening General should never decode a full wallpaper. Reuse the editor's image.
        if (!image.isEmpty()) {
            connect(sections, &QTabBar::currentChanged, sample,
                    [sample, showSample, file = image, currentBackground](int tab) {
                if (tab != 1 || sample->property("sampleReady").toBool()) return;
                sample->setProperty("sampleReady", true);
                if (!currentBackground.isNull()) {
                    showSample(currentBackground);
                    return;
                }
                QImageReader reader(file);
                const QSize size = reader.size();
                if (size.isValid())
                    reader.setScaledSize(size.scaled(QSize(240, 144) * sample->devicePixelRatioF(), Qt::KeepAspectRatio));
                auto img = reader.read();
                if (!img.isNull()) showSample(img);
            });
        }
        bg->addRow(sample);
        bg->addRow(pick);
        bg->addRow(clear);
        auto acceptImage = [this, showSample](QImage img) {
            if (img.isNull()) {
                QMessageBox::warning(this, uiText("打开失败"), uiText("背景图片"));
                return;
            }
            pending = std::move(img);
            enabled->setChecked(true);
            showSample(pending);
            changed();
        };
        bindPhotoPicker(pick, acceptImage);
        connect(clear, &QPushButton::clicked, this, [this, sample] {
            pending = {};
            image.clear();
            enabled->setChecked(false);
            sample->setProperty("original", QVariant());
            sample->clear();
            changed();
        });
        number(bg, "背景明暗", brightness);
        bg->addRow(slider);
        toggle(bg, "亚克力", "blur3", false);
    }

    void bindPhotoPicker(QPushButton *pick, std::function<void(QImage)> acceptImage) {
#ifdef CAM_OHOS
        connect(pick, &QPushButton::clicked, this, [this, pick, acceptImage] {
            static uint32_t serial = 0;
            static QPointer<QPushButton> target;
            static std::function<void(QImage)> accept;
            target = pick;
            accept = acceptImage;
            pick->setEnabled(false);
            if (!requestPhoto(++serial, [](uint32_t id, int fd) {
                // The picker completes on ArkUI. Keep the descriptor alive until Qt reads it.
                auto handle = std::shared_ptr<int>(new int(fd), [](int *p) {
                    if (*p >= 0) ::close(*p);
                    delete p;
                });
                QMetaObject::invokeMethod(qApp, [id, handle] {
                    if (id != serial || !target) return;
                    target->setEnabled(true);
                    auto done = std::exchange(accept, {});
                    target.clear();
                    if (*handle == -1) return;
                    QFile file;
                    if (*handle < 0 || !file.open(*handle, QIODevice::ReadOnly)) {
                        done({});
                        return;
                    }
                    QImageReader reader(&file);
                    reader.setAutoTransform(true);
                    const auto size = reader.size();
                    if (size.width() > 4096 || size.height() > 4096)
                        reader.setScaledSize(size.scaled(4096, 4096, Qt::KeepAspectRatio));
                    done(reader.read());
                }, Qt::QueuedConnection);
            })) {
                target.clear();
                accept = {};
                pick->setEnabled(true);
                acceptImage({});
            }
        });
#else
        connect(pick, &QPushButton::clicked, this, [this, acceptImage] {
            Backdrop candidate;
            candidate.file = harmony::getOpenFileName(this, uiText("选择背景图片"), {}, "Images (*.png *.jpg *.jpeg *.webp *.bmp)");
            if (candidate.file.isEmpty()) return;
            candidate.readImage();
            acceptImage(candidate.image);
        });
#endif
    }

    QButtonGroup *setupComponents(const QStringList &fonts) {
        auto style = page("组件样式");
        styles[0] = mobileStyles(prefs.fileName(), false);
        styles[1] = mobileStyles(prefs.fileName(), true);
        auto scheme = new QButtonGroup(this);
        scheme->setObjectName("componentScheme");
        auto choices = new QHBoxLayout;
        for (int i : {2, 1, 0}) {
            auto button = new QPushButton(i == 2 ? uiText("跟随系统") : i ? uiText("浅色") : uiText("深色"));
            button->setProperty("styleScheme", true);
            button->setCheckable(true);
            button->setAutoDefault(false);
            scheme->addButton(button, i);
            choices->addWidget(button, 1);
        }
        scheme->button(theme->currentIndex() == 0 ? 2 : int(light))->setChecked(true);
        style->addRow(uiText("主题"), choices);
        role = choice(style, "组件样式");
        role->setObjectName("componentRole");
        for (const auto &spec : appearance::specs) role->addItem(uiText(spec.title));
        if (!phone()) {
            family = choice(style, "字体");
            family->addItems({uiText("同界面"), uiText("同正文")});
            family->addItems(fonts);
        }
        size = new QSpinBox;
        size->setObjectName("componentSize");
        size->setRange(4, 144);
        size->setSpecialValueText(uiText("自动"));
        number(style, "字号", size);
        color = new QLineEdit;
        color->setPlaceholderText("#RRGGBB");
        color->setValidator(new QRegularExpressionValidator(QRegularExpression("(#[0-9a-fA-F]{6})?"), color));
        style->addRow(uiText("文字颜色"), color);
        bold = choice(style, "加粗");
        italic = choice(style, "斜体");
        for (auto box : {bold, italic}) box->addItems({uiText("自动"), uiText("是"), uiText("否")});
        auto reset = new QPushButton(uiText("恢复此项默认值"));
        reset->setAutoDefault(false);
        stylePreview->setObjectName("stylePreview");
        stylePreview->setAlignment(Qt::AlignCenter);
        stylePreview->setWordWrap(true);
        stylePreview->setMinimumHeight(92);
        stylePreview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        style->addRow(stylePreview);
        style->addRow(reset);
        for (auto box : {family, bold, italic})
            if (box) connect(box, &QComboBox::currentIndexChanged, this, &Settings::updatePreview);
        connect(size, &QSpinBox::valueChanged, this, &Settings::updatePreview);
        connect(color, &QLineEdit::textEdited, this, &Settings::updatePreview);
        showStyle();
        connect(reset, &QPushButton::clicked, this, [this] { styles[light].remove(selected); showStyle(); changed(); });
        connect(role, &QComboBox::currentIndexChanged, this, [this](int index) {
            storeStyle(); selected = index; showStyle();
        });
        connect(scheme, &QButtonGroup::idClicked, this, [this](int index) {
            // Both controls select the same application theme, including its style set.
            theme->setCurrentIndex(index == 2 ? 0 : index == 1 ? 1 : 2);
        });
        return scheme;
    }

    void bindTheme(QButtonGroup *scheme, std::function<void()> refreshParent) {
        auto refreshTheme = [this, scheme] {
            const bool white = lightMode(prefs);
            if (light != white) {
                storeStyle();
                light = white;
                const QSignalBlocker blockSize(size), blockBold(bold), blockItalic(italic);
                const QSignalBlocker blockFamily(family);
                showStyle();
            }
            scheme->button(theme->currentIndex() == 0 ? 2 : int(light))->setChecked(true);
            applyTheme(light);
            updatePreview();
        };
        connect(theme, &QComboBox::currentIndexChanged, this, [this, refreshTheme, refreshParent] {
            changed();
            if (!flush()) return;
            refreshTheme();
            if (refreshParent) refreshParent();
        });
        connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [this, refreshTheme] {
            if (theme->currentIndex() == 0) refreshTheme();
        });
    }

    void bindPersistence() {
        persist.setSingleShot(true);
        persist.setInterval(180);
        connect(&persist, &QTimer::timeout, this, [this] { flush(); });
        for (auto box : {language, face, family, bold, italic})
            if (box) connect(box, &QComboBox::currentIndexChanged, this, &Settings::changed);
        for (auto box : switches) connect(box, &QCheckBox::toggled, this, &Settings::changed);
        for (auto box : {size, brightness}) connect(box, &QSpinBox::valueChanged, this, &Settings::changed);
        connect(spacing, &QDoubleSpinBox::valueChanged, this, &Settings::changed);
        connect(color, &QLineEdit::textEdited, this, &Settings::changed);
        connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive) flush();
        });
    }

};
}
