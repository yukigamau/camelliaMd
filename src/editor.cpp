module;
#include <filesystem>
#include <QtWidgets/QtWidgets>
#include <md4c.h>

module cam.ui;
import cam.document;
import cam.markdown;

QTextTable* richTable(QTextDocument*);
QRectF cellRect(QTextTable*,int,int);

Editor::Editor(QWidget* parent):QPlainTextEdit(parent) {
    paper=new PaperLayout(document());
    document()->setDocumentLayout(paper);
    setFrameShape(QFrame::NoFrame);
    highlight=new Highlight(document());
    setFont(QFont("Microsoft YaHei UI",12));
    setVerticalScrollBar(new EditorScrollBar(this));
    choices=new PathChoices(this);
    connect(this,&QPlainTextEdit::cursorPositionChanged,this,[this]{
        if(!handlingIme&&!editingCell) choices->suggest(base,light);
    });
    updateTabStops();
    setLineWrapMode(WidgetWidth);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    document()->setDocumentMargin(24);

    refresh.setSingleShot(true);
    timeout.setSingleShot(true);
    connect(&refresh,&QTimer::timeout,this,&Editor::project);
    connect(this,&QPlainTextEdit::cursorPositionChanged,this,[this]{schedule();});
    connect(this,&QPlainTextEdit::selectionChanged,this,[this]{schedule();});
    connect(document(),&QTextDocument::contentsChange,this,[this](int,int removed,int added){
        if(!handlingIme&&(removed||added)){
            if(!editingCell) closeCell();
            scriptResults.clear();
            dirtyProjection=true;
            schedule();
        }
    });
    connect(verticalScrollBar(),&QScrollBar::valueChanged,this,[this]{schedule();});
    connect(&timeout,&QTimer::timeout,this,[this]{worker.kill();});
    connect(&worker,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status){
        finished(!code&&status==QProcess::NormalExit);
    });
    connect(&worker,&QProcess::errorOccurred,this,[this](auto err){
        if(err==QProcess::FailedToStart) finished(false);
    });
}
Editor::~Editor(){
    worker.disconnect(this);
    if(worker.state()!=QProcess::NotRunning){worker.kill();worker.waitForFinished(1000);}
}
void Editor::inputMethodEvent(QInputMethodEvent* event){
    // Qt reports preedit layout changes as document changes. Keep the
    // existing projections until the input method has finished the update.
    const auto cursor=textCursor();
    const bool changed=cursor.hasSelection()||event->replacementLength()!=0
        ||!event->commitString().isEmpty();
    {
        QScopedValueRollback<bool> guard(handlingIme,true);
        QPlainTextEdit::inputMethodEvent(event);
    }
    if(changed) choices->suggest(base,light);
    else if(!event->preeditString().isEmpty()) choices->hide();
    if(changed||textCursor().blockNumber()!=cursor.blockNumber()||refresh.isActive())
        project();
}
void Editor::setAppearance(bool value,const appearance::Styles& values){
    if(value==light&&styles==values&&property("appearanceReady").toBool()) return;
    setProperty("appearanceReady",true);
    styles=values;
    light=value;
    highlight->light=value;
    highlight->styles=values;
    highlight->code=styles.value(appearance::Code);
    const auto ink=styles.value(appearance::Body).color;
    setStyleSheet(ink.isValid()?"QPlainTextEdit {color:"+ink.name()+";}":QString());
    applyFonts();
    for(auto b:copyButtons){b->hide();b->deleteLater();}
    copyButtons.clear();
    project();
}
static bool manualBreak(QStringView text){
    if(text.endsWith(u"  ")) return true;
    int slashes=0;
    while(text.endsWith(u'\\')){++slashes;text.chop(1);}
    return slashes%2!=0;
}

void Editor::setSourceMode(bool enabled){
    if(highlight->sourceMode==enabled) return;
    closeCell();
    highlight->sourceMode=enabled;
    highlight->rehighlight();
    project();
    ensureCursorVisible();
}
void Editor::setShowBreaks(bool enabled){
    if(showBreaks==enabled) return;
    showBreaks=enabled;
    viewport()->update();
}

void Editor::focusOutEvent(QFocusEvent* event){
    choices->hide();
    QPlainTextEdit::focusOutEvent(event);
}

namespace {
const auto& ordered=editing::ordered;
const auto& quote=appearance::quotePrefix;
int sequenceNumber(QTextBlock b){
    auto m=ordered.match(b.text());
    return m.hasMatch()?m.captured(2).toInt():-1;
}
}

bool Editor::continueMarkup(){
    auto c=textCursor();
    auto b=c.block();
    if(c.hasSelection()||b.userState()>0) return false;
    auto text=b.text();
    auto q=quote.match(text),num=ordered.match(text);
    auto circle=appearance::circled.match(text);
    auto header=text.trimmed();
    if(c.atBlockEnd()&&header.startsWith('|')&&header.endsWith('|')&&
       !b.previous().text().trimmed().startsWith('|')&&!b.next().text().trimmed().startsWith('|')){
        // Let MD4C validate the header, including escaped pipes.
        int columns=0;
        for(int i=1;i<header.size();++i){
            if(header[i]=='\\'){++i;continue;}
            if(header[i]=='|') ++columns;
        }
        if(columns>=2&&columns<=128&&header.size()<=4096){
            auto rule="\n|"+QString(" --- |").repeated(columns);
            bool table=false;
            for(auto& ev:cam::parse((header+rule).toStdString()))
                if(ev.kind==cam::Event::blockStart&&ev.type==MD_BLOCK_TABLE) table=true;
            if(table){
                int first=c.position()+rule.size()+3;
                c.beginEditBlock();
                c.insertText(rule+"\n|"+QString("  |").repeated(columns));
                c.setPosition(first);
                c.endEditBlock();
                setTextCursor(c);
                if(!highlight->sourceMode) openCell(b.blockNumber(),1,0);
                return true;
            }
        }
    }
    static const QRegularExpression bullet(R"(^([ \t]*[-+*][ \t]+)(\[[ xX]\][ \t]+)?)");
    auto item=bullet.match(text);
    QString next;
    int length=0;
    if(q.hasMatch()){
        next=q.captured();length=next.size();
        if(next.endsWith('>')) next+=' ';
    }else if(circle.hasMatch()){
        length=circle.capturedLength();
        QChar number=circle.captured(2).at(0);
        if(number==u'㊿'&&!text.mid(length).trimmed().isEmpty()) return false;
        QChar following=number==u'⑳'?QChar(u'㉑'):number==u'㉟'?QChar(u'㊱'):QChar(number.unicode()+1);
        next=circle.captured(1)+following+circle.captured(3);
    }else if(num.hasMatch()){
        length=num.capturedLength();
        next=num.captured(1)+QString::number(sequenceNumber(b)+1)+num.captured(3)+" ";
    }else if(item.hasMatch()){
        length=item.capturedLength();
        next=item.captured(1)+(item.capturedLength(2)>0?"[ ] ":"");
    }else return false;
    if(c.positionInBlock()<length) return false;
    c.beginEditBlock();
    if(text.mid(length).trimmed().isEmpty()){
        c.movePosition(QTextCursor::StartOfBlock);
        c.movePosition(QTextCursor::EndOfBlock,QTextCursor::KeepAnchor);
        c.removeSelectedText();
    }else{
        if(circle.hasMatch()) c.insertBlock();
        c.insertBlock();
        c.insertText(next);
    }
    normalizeLists(c);
    c.endEditBlock();setTextCursor(c);
    return true;
}

void Editor::keyPressEvent(QKeyEvent* event){
    if(!isReadOnly()&&choices->handle(event)) return;
    if(!isReadOnly()&&!highlight->sourceMode&&!textCursor().hasSelection()){
        auto current=textCursor();
        auto p=previews.value(current.blockNumber());
        auto table=richTable(p.rich.get());
        if(table&&p.first<p.last&&document()->findBlockByNumber(p.first).text().contains('|')
           &&!(event->modifiers()&(Qt::ControlModifier|Qt::AltModifier))&&
           (!event->text().isEmpty()||event->key()==Qt::Key_Delete||event->key()==Qt::Key_Backspace)){
            int row=qBound(0,current.blockNumber()-p.first-1,table->rows()-1);
            int column=qBound(0,int(current.block().text().left(current.positionInBlock()).count('|'))-1,table->columns()-1);
            openCell(p.first,row,column);
            if(gridStart>=0&&event->key()!=Qt::Key_Return&&event->key()!=Qt::Key_Enter)
                QApplication::sendEvent(cell,event);
            return;
        }
    }
    if(!isReadOnly()&&event->key()==Qt::Key_Tab&&!(event->modifiers()&~Qt::KeypadModifier)){
        auto c=textCursor();c.beginEditBlock();
        c.insertText(literalTab?"\t":"    ");
        normalizeLists(c);c.endEditBlock();setTextCursor(c);return;
    }
    if(!isReadOnly()&&(event->key()==Qt::Key_Return||event->key()==Qt::Key_Enter)
        &&!(event->modifiers()&~Qt::KeypadModifier)&&continueMarkup()) return;
    if(doubleBreak&&!highlight->sourceMode&&!(event->modifiers()&~Qt::ShiftModifier)
       &&(event->key()==Qt::Key_Up||event->key()==Qt::Key_Down||event->key()==Qt::Key_Left||event->key()==Qt::Key_Right)){
        auto old=textCursor();
        QPlainTextEdit::keyPressEvent(event);
        bool forward=event->key()==Qt::Key_Down||event->key()==Qt::Key_Right;
        auto c=textCursor();
        auto b=c.block();
        if(b!=old.block()&&b.text().isEmpty()&&b.userState()<=0&&b.previous().isValid()&&b.next().isValid()){
            auto mode=event->modifiers()&Qt::ShiftModifier?QTextCursor::KeepAnchor:QTextCursor::MoveAnchor;
            auto target=b;
            while(target.isValid()&&target.text().isEmpty()&&target.userState()<=0)
                target=forward?target.next():target.previous();
            if(!target.isValid()&&forward) target=document()->lastBlock();
            if(target.isValid()){
                bool horizontal=event->key()==Qt::Key_Left||event->key()==Qt::Key_Right;
                if(horizontal) c.setPosition(target.position()+(forward?0:target.length()-1),mode);
                else{
                    c.setVerticalMovementX(old.verticalMovementX());
                    if(!c.movePosition(forward?QTextCursor::Down:QTextCursor::Up,mode,qAbs(target.blockNumber()-b.blockNumber())))
                        c.setPosition(target.position(),mode);
                }
                setTextCursor(c);
            }
        }
        return;
    }
    const bool paragraph=doubleBreak&&!highlight->sourceMode&&!(event->modifiers()&~Qt::KeypadModifier);
    if(isReadOnly() || (event->key()!=Qt::Key_Return && event->key()!=Qt::Key_Enter)
       || (!paragraph&&(event->modifiers() & ~Qt::KeypadModifier)!=Qt::ShiftModifier)){
        const auto key=event->key();
        const bool printable=!event->text().isEmpty()&&event->text().at(0).isPrint()&&
                             !(event->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier));
        const bool adjust=!isReadOnly()&&(key==Qt::Key_Backspace||key==Qt::Key_Delete||
            event->matches(QKeySequence::Cut)||(printable&&(textCursor().hasSelection()||
            (event->text().size()==1&&(event->text()[0].isSpace()||event->text()[0]=='.'||
              event->text()[0]==')'||editing::circleNumber(event->text()[0]))))));
        if(adjust){
            auto c=textCursor();int rev=document()->revision();c.beginEditBlock();
            QPlainTextEdit::keyPressEvent(event);
            if(document()->revision()!=rev){auto current=textCursor();c.setPosition(current.anchor());c.setPosition(current.position(),QTextCursor::KeepAnchor);normalizeLists(c);setTextCursor(c);}
            c.endEditBlock();
        }else QPlainTextEdit::keyPressEvent(event);
        return;
    }
    auto cursor=textCursor();
    cursor.beginEditBlock();
    cursor.removeSelectedText();
    auto block=cursor.block();
    const auto prefix=block.text().left(cursor.positionInBlock());
    // The highlighter carries fence state across code and Mermaid source lines.
    bool literal=block.previous().userState()>0 || block.userState()>0;
    if(!literal){
        for(auto b=block;b.isValid();b=b.previous()){
            if(b.userState()>0||b.previous().userState()>0) continue;
            auto line=b.text().trimmed();
            if(line=="$$") literal=!literal;
            if(line.startsWith("\\[")){
                auto end=texmarks::display(b);
                if(end.isValid()&&end.blockNumber()>=block.blockNumber()){literal=true;break;}
                if(!end.isValid()&&texmarks::closing(line,']')<0){literal=true;break;}
            }
            if(line.endsWith("\\]")&&!literal) break;
        }
    }
    if(paragraph&&!literal) cursor.insertBlock();
    if(!paragraph&&!literal&&!manualBreak(prefix))
        cursor.insertText(prefix.endsWith(' ')?" ":"  ");
    cursor.insertBlock();
    normalizeLists(cursor);
    cursor.endEditBlock();
    setTextCursor(cursor);
    event->accept();
}

void Editor::normalizeLists(QTextCursor& cursor){
    auto changes=editing::numbering(document());
    // QTextCursor instances track document edits; apply backwards so offsets stay valid.
    for(auto it=changes.crbegin();it!=changes.crend();++it){
        QTextCursor fix(document());fix.setPosition(it->pos);
        fix.setPosition(it->pos+it->length,QTextCursor::KeepAnchor);fix.insertText(it->value);
    }
}
static void replaceEditedText(Editor* edit,const QString& next){
    if(edit->isReadOnly())return;
    auto old=edit->document()->toRawText().replace(QChar::ParagraphSeparator,'\n');
    if(old==next)return;
    int prefix=0;while(prefix<old.size()&&prefix<next.size()&&old[prefix]==next[prefix])++prefix;
    int suffix=0;while(suffix<old.size()-prefix&&suffix<next.size()-prefix&&old[old.size()-1-suffix]==next[next.size()-1-suffix])++suffix;
    auto current=edit->textCursor();
    QTextCursor change(edit->document());change.beginEditBlock();
    change.setPosition(prefix);change.setPosition(old.size()-suffix,QTextCursor::KeepAnchor);
    change.insertText(next.mid(prefix,next.size()-prefix-suffix));change.endEditBlock();
    edit->setTextCursor(current);
}
void Editor::convertTabs(int operation){
    replaceEditedText(this,editing::convertTabs(document()->toRawText().replace(QChar::ParagraphSeparator,'\n'),operation));
}
void Editor::convertFormulaMarks(){
    replaceEditedText(this,editing::convertAI(document()->toRawText().replace(QChar::ParagraphSeparator,'\n')));
}
void Editor::insertFormula(){
    if(isReadOnly())return;
    auto c=textCursor();auto block=c.block();QString selected=c.selectedText();
    c.beginEditBlock();
    if(c.hasSelection()&&!selected.contains(QChar::ParagraphSeparator)){
        int start=c.selectionStart();c.insertText("$"+selected+"$");c.setPosition(start+1+selected.size());
    }else if(block.text().trimmed().isEmpty()||c.atBlockStart()){
        bool empty=block.text().trimmed().isEmpty();
        c.movePosition(QTextCursor::StartOfBlock);
        if(empty)c.movePosition(QTextCursor::EndOfBlock,QTextCursor::KeepAnchor);
        int start=c.selectionStart();c.insertText(empty?"$$\n\n$$":"$$\n\n$$\n\n");c.setPosition(start+3);
    }else{
        int start=c.position();c.insertText("$$");c.setPosition(start+1);
    }
    c.endEditBlock();setTextCursor(c);setFocus();project();
}
void Editor::setZoom(int percent){
    percent=qBound(50,percent,250);
    if(zoom==percent) return;
    zoom=percent;
    applyFonts();
    project();
    if(zoomChanged) zoomChanged(zoom);
}
void Editor::applyFonts(){
    auto face=styles.value(appearance::Body).font(QFont("Microsoft YaHei UI",12));
    face.setPointSizeF(12.*zoom/100);
    setFont(face);
    highlight->rehighlight();
    updateTabStops();
}
void Editor::wheelEvent(QWheelEvent* e){
    if(!(e->modifiers()&Qt::ControlModifier)){
        wheelRemainder=0;
        QPlainTextEdit::wheelEvent(e);
        return;
    }
    wheelRemainder+=e->angleDelta().y();
    int steps=wheelRemainder/120;
    wheelRemainder%=120;
    setZoom(zoom+steps*10);
    e->accept();
}
void Editor::schedule(){
    if(!projecting) refresh.start(12);
}
void Editor::pump(){
    if(!running.isEmpty()||jobs.isEmpty()) return;
    running=jobs.dequeue();
    QStringList args{running[1]=='G'?"--flow":"--math"};
    if(running[0]=='L') args<<"--light";
    worker.start(QCoreApplication::applicationDirPath()+"/camelliaRender.exe",args);
    if(!running.isEmpty()){
        worker.write(running.mid(2).toUtf8());
        worker.closeWriteChannel();
        timeout.start(5000);
    }
}
void Editor::finished(bool ok){
    timeout.stop();
    auto key=running;
    running.clear();
    auto bytes=worker.readAllStandardOutput();
    worker.readAllStandardError();
    auto im=ok?QImage::fromData(bytes,"PNG"):QImage{};
    if(ok&&!im.isNull()) {
        im.setDevicePixelRatio(2);
        images.insert(key,new QImage(im),1+int(im.sizeInBytes()/1024));
    } else {
        if(failed.size()>128) failed.clear();
        failed.insert(key);
    }
    schedule();
    QTimer::singleShot(0,this,&Editor::pump);
}
QImage Editor::fetch(const QString& source){
    const QString key=(light?"L":"D")+source;
    if(auto* i=images.object(key)){
        auto im=*i;
        im.setDevicePixelRatio(200./zoom);
        return im;
    }
    if(key.size()<65536&&!failed.contains(key)&&key!=running&&!jobs.contains(key))
        jobs.enqueue(key);
    return {};
}

static const QRegularExpression task(R"(^\s*(?:[-+*]|\d+[.)])\s+\[([ xX])\](?:\s|$))");

Editor::Preview Editor::paragraph(QString source,int width,int number,bool indentFirst){
    using E=cam::Event;
    if(source.size()>65536||source.trimmed().isEmpty()) return {};
    if(source.trimmed().startsWith('>')&&!quote.match(source).hasMatch())
        source.insert(source.indexOf('>'),'\\');
    // MD4C emits link start/end with no text for [](...). Escape the
    // opening bracket outside code spans so that the literal remains visible.
    if(source.contains("[](")){
        int ticks=0;
        for(int i=0;i<source.size();++i){
            if(source[i]=='\\'){++i;continue;}
            if(source[i]=='\x60'){
                int run=1;while(i+run<source.size()&&source[i+run]=='\x60') ++run;
                if(!ticks||ticks==run) ticks=ticks?0:run;
                i+=run-1;continue;
            }
            if(!ticks&&(!i||source[i-1]!='!')&&QStringView(source).mid(i,3)==u"[]("){
                source.insert(i,'\\');++i;
            }
        }
    }
    source=texmarks::normalize(source);
    bool circle=appearance::circled.match(source).hasMatch();
    const bool list=editing::ordered.match(source).hasMatch()||editing::bullet.match(source).hasMatch()||circle;
    int indentation=editing::indent(source);
    if(list&&indentation>0){int pos=0;while(pos<source.size()&&(source[pos]==' '||source[pos]=='\t'))++pos;source=source.mid(pos);}

    int paraRole=appearance::Body;
    auto heading=appearance::atx.match(source);
    if(heading.hasMatch())paraRole=appearance::H1+heading.capturedLength(1)-1;
    else if(list)paraRole=appearance::List;
    else if(quote.match(source).hasMatch())paraRole=appearance::Quote;
    bool indentParagraph=styles.value(paraRole).indent&&(paraRole!=appearance::Body||indentFirst);
    if(!indentParagraph&&!circle&&!source.contains('&')&&!source.contains('|')&&!source.contains(QRegularExpression(R"([\[\]*_~#$>\x60]|^\s*([-+]|\d+[.)]))"))) return {};
    // Keep glyphs as text until the widget paint pass, including fractional DPI.
    auto layoutDoc=std::make_shared<QTextDocument>();
    auto& doc=*layoutDoc;
    doc.setUndoRedoEnabled(false);
    doc.documentLayout()->setPaintDevice(viewport());
    doc.setDocumentMargin(0);
    doc.setDefaultFont(font());
    auto opt=doc.defaultTextOption();
    opt.setTabStopDistance(tabStopDistance());
    opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    doc.setDefaultTextOption(opt);
    using namespace appearance;
    auto css=[&](int role){
        const auto spec=specs[role];
        const auto s=styles.value(role);
        QString out;
        if(s.color.isValid())
            out+=QString("color:rgb(%1,%2,%3);").arg(s.color.red()).arg(s.color.green()).arg(s.color.blue());
        else if(spec.color) out+="color:"+QString(spec.color)+";";
        if(!s.family.isEmpty()){
            auto name=s.family;
            name.remove(QRegularExpression("[;{}'\"]"));
            out+="font-family:\""+name.toHtmlEscaped()+"\";";
        }
        if(s.bold||spec.bold) out+=s.bold.value_or(spec.bold)?"font-weight:bold;":"font-weight:normal;";
        if(s.italic||spec.italic) out+=s.italic.value_or(spec.italic)?"font-style:italic;":"font-style:normal;";
        return out;
    };
    auto span=[&](int role){return "<span style='"+css(role)+"'>";};
    QString padding=list?QString("&nbsp;").repeated(qMin(80,indentation)):QString();
    QString html=padding,math;
    if(circle){
        auto m=appearance::circled.match(source);
        html+=span(List)+"<span style='color:#4994c4'>"+m.captured(2)+"</span>";
        if(!m.captured(3).isEmpty())html+="&nbsp;";
        source=source.mid(m.capturedEnd());
    }
    bool rich=indentParagraph||circle||source.contains("\\[]("), collecting=false, alt=false;
    int count=0, strong=0, emphasis=0;
    auto photo=[&](const QString& value)->QString{
        QString filename=editing::localImagePath(base,value);
        if(filename.isEmpty()) return {};
        QImageReader reader(filename);
        auto size=reader.size();
        if(!size.isValid()||qint64(size.width())*size.height()>12000000) return {};
        if(size.width()>width||size.height()>480) size.scale(width,480,Qt::KeepAspectRatio);
        reader.setScaledSize(size);
        auto img=reader.read();
        if(img.isNull()) return {};
        auto id="photo:"+QString::number(++count);
        doc.addResource(QTextDocument::ImageResource,QUrl(id),img);
        return "<img src='"+id+"'>";
    };
    const auto utf8=source.toStdString();
    int mathOffset=-1;
    for(auto& e:cam::parse(utf8,true)){
        QString value=QString::fromStdString(e.value);
        if(e.kind==E::blockStart){
            if(e.type==MD_BLOCK_TABLE){
                rich=true;html+="<table width='100%' cellspacing='0' cellpadding='5' border='1' style='border-color:#383838'>";
            } else if(e.type==MD_BLOCK_TR) html+="<tr>";
            else if(e.type==MD_BLOCK_TH) html+="<th style='"+css(Header)+"'>";
            else if(e.type==MD_BLOCK_TD) html+="<td style='"+css(Cell)+"'>";
            else if(e.type==MD_BLOCK_H){
                html+="<span style='"+css(H1+int(e.level)-1)+"font-size:"
                    +QString::number((23-int(e.level)*2)*zoom/100.)+"pt;'>";
                rich=true;
            } else if(e.type==MD_BLOCK_QUOTE){html+=span(Quote)+" ";rich=true;}
            else if(e.type==MD_BLOCK_LI){
                html+=span(List);
                static const QRegularExpression marker(R"(^\s*(\d+[.)]))");
                auto m=marker.match(source);
                // Draw task markers locally. Unicode ballot-box glyphs cause an expensive
                // font fallback on Windows and may be missing entirely.
                auto match=task.match(source);
                if(match.hasMatch()){
                    QImage box(32,32,QImage::Format_ARGB32_Premultiplied);
                    box.fill(Qt::transparent);
                    bool checked=match.captured(1)!=" ";
                    QPainter pen(&box);
                    pen.setRenderHint(QPainter::Antialiasing);
                    auto accent=QColor(window()->property("accent").toString());
                    if(!accent.isValid()) accent=theme::rose;
                    pen.setPen(QPen(accent,2.5));
                    if(checked) pen.setBrush(accent);
                    pen.drawRoundedRect(QRectF(2,2,28,28),5,5);
                    if(checked){
                        pen.setPen(QPen(accent.lightness()>140?Qt::black:Qt::white,3,Qt::SolidLine,Qt::RoundCap));
                        pen.drawLine(8,16,14,22);
                        pen.drawLine(14,22,24,10);
                    }
                    pen.end();
                    doc.addResource(QTextDocument::ImageResource,QUrl("task:box"),box);
                    html+="<img src='task:box' width='15' height='15' style='vertical-align:middle'>&nbsp; ";
                }
                else html+="<span style='color:#4994c4'>"+(m.hasMatch()?(number>=0?QString::number(number)+m.captured(1).right(1):m.captured(1))+" ":QString("• "))+"</span>";
                rich=true;
            } else if(e.type==MD_BLOCK_HR){html+="<hr>";rich=true;}
        } else if(e.kind==E::blockEnd){
            if(e.type==MD_BLOCK_TABLE) html+="</table>";
            if(e.type==MD_BLOCK_TR) html+="</tr>";
            if(e.type==MD_BLOCK_TH) html+="</th>";
            if(e.type==MD_BLOCK_TD) html+="</td>";
            if(e.type==MD_BLOCK_H||e.type==MD_BLOCK_LI) html+="</span>";
            if(e.type==MD_BLOCK_QUOTE) html+="</span>";
        } else if(e.kind==E::content){
            if(alt) continue;
            if(collecting){
                if(math.isEmpty()&&e.offset!=std::string::npos)
                    mathOffset=QString::fromUtf8(utf8.data(),e.offset).size();
                math+=value;
            }
            else if(e.type==MD_TEXT_HTML){html+=mdhtml::fragment(value,photo);rich=true;}
            else if(e.type==MD_TEXT_ENTITY){html+=mdhtml::text(value);rich=true;}
            else html+=value.toHtmlEscaped();
        } else {
            bool open=e.kind==E::spanStart;
            rich=true;
            switch(e.type){
            case MD_SPAN_STRONG:
                strong+=open?1:-1;
                html+=open?span(emphasis?Both:Strong):"</span>";
                break;
            case MD_SPAN_EM:
                emphasis+=open?1:-1;
                html+=open?span(strong?Both:Emphasis):"</span>";
                break;
            case MD_SPAN_DEL: html+=open?"<s>"+span(Strike):"</span></s>";break;
            case MD_SPAN_CODE:
                html+=open?"<a href='camellia:inline' style='text-decoration:none;'>"+span(Inline):"</span></a>";
                break;
            case MD_SPAN_A: html+=open?"<u>"+span(Link):"</span></u>";break;
            case MD_SPAN_IMG: {
                alt=open;
                if(!open) break;
                auto image=photo(value);
                if(image.isEmpty()){
                    if(!list)return {};
                    html+="![]("+value.toHtmlEscaped()+")";
                }else html+=image;
                break;
            }
            case MD_SPAN_LATEXMATH: case MD_SPAN_LATEXMATH_DISPLAY:
                collecting=open;
                if(open){math.clear();break;}
                if(auto image=fetch("M"+math);!image.isNull()){
                    // Qt AlignMiddle puts the image centre half an x-height
                    // above the text baseline. Balance the transparent margins
                    // using the TeX box baseline, including superscripts/depth.
                    bool valid=false;
                    auto baseline=image.text("tex-baseline").toDouble(&valid);
                    auto scale=image.devicePixelRatio();
                    auto xHeight=QFontMetricsF(font(),viewport()).xHeight();
                    int pad=valid?qRound(2*baseline-image.height()-xHeight*scale):0;
                    if(pad&&qAbs(pad)<image.height()){
                        QImage aligned(image.width(),image.height()+qAbs(pad),QImage::Format_ARGB32_Premultiplied);
                        aligned.fill(Qt::transparent);
                        aligned.setDevicePixelRatio(scale);
                        QPainter paint(&aligned);
                        paint.drawImage(QPointF(0,qMax(0,-pad)/scale),image);
                        paint.end();
                        image=aligned;
                    }
                    auto id="math:"+QString::number(mathOffset)+":"+QString::number(++count);
                    doc.addResource(QTextDocument::ImageResource,QUrl(id),image);
                    auto size=image.deviceIndependentSize().toSize();
                    if(size.width()>width) size.scale(width,2000,Qt::KeepAspectRatio);
                    html+=QString("<img src='%1' width='%2' height='%3' style='vertical-align:middle'>")
                        .arg(id).arg(size.width()).arg(size.height());
                } else return {};
                break;
            default: return {};
            }
        }
    }
    if(circle) html+="</span>";
    if(html.contains("<caption>")){
        static const QRegularExpression caption(R"((<table\b[^>]*>)\s*<caption>(.*?)</caption>)",QRegularExpression::DotMatchesEverythingOption);
        html.replace(caption,"<p><b>\\2</b></p>\\1");
    }
    if(!rich||html.isEmpty()) return {};
    if(indentParagraph&&!html.contains("<table")&&!html.contains("<hr"))
        html="<p style='text-indent:"+QString::number(QFontMetricsF(font()).horizontalAdvance("山茶"))+"px;margin:0;'>"+html+"</p>";
    doc.setHtml(theme::style("<body style='"+css(Body)+"'>"+html+"</body>",light,true));
    if(source.contains('#')){
        auto matches=rgbLiteral.globalMatch(doc.toRawText());
        QList<QRegularExpressionMatch> marks;
        while(matches.hasNext()) marks.append(matches.next());
        int edge=qMax(10,qRound(fontMetrics().height()*.76));
        while(!marks.isEmpty()){
            auto m=marks.takeLast();
            QImage chip((edge+3)*2,edge*2,QImage::Format_ARGB32_Premultiplied);
            chip.fill(Qt::transparent);chip.setDevicePixelRatio(2);
            {QPainter painter(&chip);paintColorChip(painter,{},edge,cssColor(m.captured()));}
            auto id="chip:"+m.captured().mid(1);
            doc.addResource(QTextDocument::ImageResource,QUrl(id),chip);
            QTextImageFormat fmt;fmt.setName(id);fmt.setWidth(edge+3);fmt.setHeight(edge);
            fmt.setVerticalAlignment(QTextCharFormat::AlignMiddle);
            QTextCursor cursor(&doc);cursor.setPosition(m.capturedStart());cursor.insertImage(fmt);
        }
    }
    doc.setTextWidth(width);
    int h=qCeil(doc.size().height());
    if(h<1||h>1800) return {};
    return {{},0,0,std::move(layoutDoc)};
}

void Editor::updateTabStops(){
    QFontMetricsF metrics(highlight->codeFont(font()),viewport());
    setTabStopDistance(metrics.horizontalAdvance(QStringLiteral("    ")));
}

void Editor::positionButtons(const QHash<int,int>& fences){
    QSet<int> visible;
    for(auto it=fences.cbegin();it!=fences.cend();++it){
        int line=it.key();
        auto b=document()->findBlockByNumber(line);
        auto rect=blockBoundingGeometry(b).translated(contentOffset());
        if(rect.top()<0||rect.top()>=viewport()->height()) continue;
        bool script=scripts.contains(line);
        int buttonWidth=script?98:64;
        int x=viewport()->width()-int(document()->documentMargin())-buttonWidth;
        if(!script&&b.layout()->lineCount() && b.layout()->lineAt(0).naturalTextRect().right()>=x-4) continue;
        visible.insert(line);
        auto& button=copyButtons[line];
        if(!button){
            button=new QToolButton(viewport());
            button->setFont(window()->font());
            button->setObjectName("copyCode");
            button->setFocusPolicy(Qt::NoFocus);
            button->setAccessibleName("复制代码");
            button->setText("复制");
            button->setToolTip("复制代码块内容");
            button->setCursor(Qt::PointingHandCursor);
            button->setStyleSheet(theme::style(R"(
                QToolButton {color:#88abda;background:#303030;border:none;
                    border-radius:5px;padding:0;font-size:12px;}
                QToolButton:hover {background:#383838;}
                QToolButton:pressed {background:#141414;}
            )",light));
            auto reset=new QTimer(button);
            reset->setSingleShot(true);
            connect(reset,&QTimer::timeout,button,[button]{button->setText("复制");});
            connect(button,&QToolButton::clicked,this,[this,line,button,reset]{
                if(scripts.contains(line)){previewScript(line);return;}
                int end=button->property("endLine").toInt();
                QString code;
                auto row=document()->findBlockByNumber(line).next();
                for(int i=line+1;i<end&&row.isValid();++i,row=row.next()){
                    if(i!=line+1) code+='\n';
                    code+=row.text();
                }
                QApplication::clipboard()->setText(code);
                button->setText("已复制");
                reset->start(1400);
            });
        }
        button->setProperty("endLine",it.value());
        button->setObjectName(script?"scriptPreview":"copyCode");
        if(script||button->text()!="已复制") button->setText(script?(scriptResults.contains(line)?"显示源码":"预览脚本"):"复制");
        button->setToolTip(script?"仅在信任文档时点击，使用独立进程运行此段 JavaScript":"复制代码块内容");
        button->setAccessibleName(button->text());
        button->setGeometry(x,qRound(rect.top()),buttonWidth,qBound(18,fontMetrics().height(),24));
        button->show();
    }
    for(auto it=copyButtons.begin();it!=copyButtons.end();){
        if(visible.contains(it.key())){++it;continue;}
        it.value()->hide();
        it.value()->deleteLater();
        it=copyButtons.erase(it);
    }
}

// The editable document never contains generated text or replacement characters.
// Only the display geometry and the viewport paint pass see the previews.
void Editor::project(){
    if(projecting) return;
    projecting=true;
    const bool changed=dirtyProjection;
    dirtyProjection=false;
    refresh.stop();
    jobs.clear();
    previews.clear();scripts.clear();
    activeMath();
    if(highlight->sourceMode){
        frames.clear();
        setExtraSelections({});
        positionButtons({});
        paper->extra.clear();
        paper->requestUpdate();
        projecting=false;
        viewport()->update();
        return;
    }
    auto cursor=textCursor();
    int a=document()->findBlock(cursor.selectionStart()).blockNumber();
    int z=document()->findBlock(cursor.selectionEnd()).blockNumber();
    int first=firstVisibleBlock().blockNumber();
    const int width=qMax(48,viewport()->width()-2*int(document()->documentMargin())-4);
    int limit=first+viewport()->height()/qMax(1,fontMetrics().height())+24;
    QHash<int,int> extra, fences;
    if(!changed) for(auto it=paper->extra.cbegin();it!=paper->extra.cend();++it) if(it.key()<first-4) extra.insert(it.key(),it.value());
    QList<QTextEdit::ExtraSelection> hidden;
    frames.clear();
    static const QRegularExpression start(R"(^ {0,3}(\x60{3,}|~{3,})\s*(\S*).*$)");
    for(auto b=document()->begin();b.isValid()&&b.blockNumber()<=limit;b=b.next()){
        int n=b.blockNumber();
        auto s=b.text();
        // Keep source blocks addressable, but compact a run of blank lines
        // outside the selection. Fence and math interiors are skipped below.
        if(s.trimmed().isEmpty()){
            if(n<a||n>z){
                const bool initial=b.previous().isValid()&&!b.previous().text().trimmed().isEmpty();
                const int gap=initial?qMax(8,qRound(fontMetrics().height()*.45)):1;
                auto natural=paper->QPlainTextDocumentLayout::blockBoundingRect(b).height();
                if(!b.next().isValid()) natural-=document()->documentMargin();
                extra[n]=gap-qRound(natural);
            }
            continue;
        }
        auto m=start.match(s);
        QString displayBody;
        auto displayEnd=s.trimmed().startsWith("\\[")?texmarks::display(b,&displayBody):QTextBlock();
        Preview p;
        int end=n;
        static const QRegularExpression separator(R"(^\s*\|?\s*:?-+:?\s*(\|\s*:?-+:?\s*)+\|?\s*$)");
        static const QRegularExpression scriptOpen(R"(^\s*<script\s*>)",QRegularExpression::CaseInsensitiveOption);
        auto script=scriptOpen.match(s);
        auto htmlEnd=s.contains('<')?mdhtml::blockEnd(b):QTextBlock();
        if(script.hasMatch()){
            auto tail=b;
            auto js=s.mid(script.capturedEnd());
            while(!js.contains("</script>",Qt::CaseInsensitive)&&tail.next().isValid()&&js.size()<65536){
                tail=tail.next();js+="\n"+tail.text();
            }
            int stop=js.indexOf("</script>",0,Qt::CaseInsensitive);
            if(stop<0||js.size()>65536) continue;
            b=tail;end=b.blockNumber();
            if(end<first-4) continue;
            scripts[n]=js.left(stop);
            fences.insert(n,end);
            if(!scriptResults.contains(n)||cursor.hasSelection()) continue;
            auto markup=scriptResults.value(n);
            try{p=paragraph(markup,width);}catch(...){continue;}
            if(!p.rich) continue;
        }else if(htmlEnd.isValid()&&htmlEnd!=b){
            QString block=s;
            while(b!=htmlEnd){b=b.next();block+="\n"+b.text();}
            end=b.blockNumber();
            if(end<first-4||(a<=end&&z>=n)) continue;
            try{p=paragraph(block,width);}catch(...){continue;}
            if(!p.rich) continue;
        }else if(s.contains('|')&&b.next().isValid()&&separator.match(b.next().text()).hasMatch()){
            QString table=s;
            while(b.next().isValid()&&b.next().text().contains('|')){
                b=b.next();
                if(table.size()<8192) table+="\n"+b.text();
            }
            end=b.blockNumber();
            if(end<first-4||table.size()>=8192||(cursor.hasSelection()&&a<=end&&z>=n)) continue;
            try{p=paragraph(table,width);}catch(...){continue;}
            if(!p.rich) continue;
        } else if(displayEnd.isValid()){
            b=displayEnd;
            end=b.blockNumber();
            if(displayBody.isEmpty()||end<first-4||(a<=end&&z>=n)) continue;
            p.image=fetch("M"+displayBody);
            if(p.image.isNull()) continue;
        } else if(m.hasMatch()||s.trimmed()=="$$"){
            bool diagram=m.hasMatch();
            auto mark=diagram?m.captured(1):QString("$$");
            QString body;
            auto tail=b.next();
            for(;tail.isValid();tail=tail.next()){
                auto line=tail.text().trimmed();
                if(line==mark||(diagram && line.size()>mark.size() && line==QString(line.size(),mark[0]))) break;
                if(body.size()<65536) body+=tail.text()+"\n";
            }
            if(diagram){
                const int stop=tail.isValid()?tail.blockNumber():document()->blockCount();
                if(n>=first) fences.insert(n,stop);
                const int last=tail.isValid()?stop:stop-1;
                if(last>=first)
                    frames.append({n,last});
            }
            if(!tail.isValid()) break;
            b=tail;
            end=b.blockNumber();
            if((diagram&&m.captured(2)!="mermaid")||body.trimmed().isEmpty()||end<first-4||
               (a<=end&&z>=n)) continue;
            p.image=fetch((diagram?"G":"M")+body.trimmed());
            if(p.image.isNull()) continue;

        } else {
            if(n<first-4||(n>=a&&n<=z)) continue;
            // Keep hard-break syntax in the source only, not in rich text.
            if(b.next().isValid()&&manualBreak(s)){
                if(s.endsWith('\\')) s.chop(1);
                else while(s.endsWith(' ')) s.chop(1);
            }
            auto previous=b.previous();
            bool firstLine=!previous.isValid()||previous.text().trimmed().isEmpty()||
                appearance::atx.match(previous.text()).hasMatch()||editing::ordered.match(previous.text()).hasMatch()||
                editing::bullet.match(previous.text()).hasMatch()||editing::circled.match(previous.text()).hasMatch()||
                editing::fence.match(previous.text()).hasMatch()||previous.text().trimmed()=="$$";
            try{p=paragraph(s,width,sequenceNumber(b),firstLine);}catch(...){continue;}
            if(!p.rich) continue;
        }
        if(!p.image.isNull()&&p.image.deviceIndependentSize().width()>width)
            p.image.setDevicePixelRatio(double(p.image.width())/width);
        p.first=n;p.last=end;
        if(end-n>256) continue;
        int height=qCeil(p.rich?p.rich->size().height():p.image.deviceIndependentSize().height());
        int free=0;
        for(auto row=document()->findBlockByNumber(n);row.isValid()&&row.blockNumber()<=end;row=row.next()){
            free+=int(paper->QPlainTextDocumentLayout::blockBoundingRect(row).height());
            previews.insert(row.blockNumber(),p);
        }
        if(end>n){
            // Collapsed blocks can be shorter than the source glyphs. Suppress
            // native text before painting the overlay, including its last row.
            QTextEdit::ExtraSelection mask;
            mask.cursor=QTextCursor(document()->findBlockByNumber(n));
            mask.cursor.setPosition(b.position()+b.length()-1,QTextCursor::KeepAnchor);
            mask.format.setForeground(Qt::transparent);
            mask.format.setFontUnderline(false);
            hidden.append(mask);
        }
        if(gridStart==n) height+=34;
        if(height>free) extra[end]=height-free+2;
        else if(end>n&&p.rich&&height+6<free){
            // A long HTML table can have many more source lines than
            // visible rows. Retain the text blocks for source navigation.
            int remaining=qMax(height+6,end-n+1);
            for(auto row=document()->findBlockByNumber(n);row.isValid()&&row.blockNumber()<=end;row=row.next()){
                int h=remaining/(end-row.blockNumber()+1);
                remaining-=h;
                extra[row.blockNumber()]=h-qRound(paper->QPlainTextDocumentLayout::blockBoundingRect(row).height());
            }
        }
    }
    // Frame editable Mermaid source, but leave a rendered diagram unboxed.
    frames.removeIf([this](const CodeFrame& f){return previews.contains(f.first);});
    // Reserve breathing room without inserting blank lines into the source.
    for(const auto& frame:frames){
        auto before=document()->findBlockByNumber(frame.first).previous();
        auto after=document()->findBlockByNumber(frame.last).next();
        if(before.isValid()&&!before.text().isEmpty()&&(frame.first-1>=first-4||!extra.contains(frame.first-1))) extra[frame.first-1]+=8;
        if(after.isValid()&&!after.text().isEmpty()) extra[frame.last]+=8;
    }
    if(extra!=paper->extra){
        paper->extra=extra;
        paper->requestUpdate();
    }
    setExtraSelections(hidden);
    positionButtons(fences);
    positionCell();
    projecting=false;
    viewport()->update();
    pump();
}
void Editor::changeEvent(QEvent* e){
    QPlainTextEdit::changeEvent(e);
    if(e->type()==QEvent::DevicePixelRatioChange || e->type()==QEvent::FontChange){
        updateTabStops();
        schedule();
    }
}
void Editor::resizeEvent(QResizeEvent* event){
    QPlainTextEdit::resizeEvent(event);
    schedule();
}
void Editor::drawFrames(QPainter& painter){
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    const auto first=firstVisibleBlock();
    const int visibleEnd=first.blockNumber()+viewport()->height()/qMax(1,fontMetrics().height())+32;
    const qreal inset=document()->documentMargin()-12;
    for(auto range:frames){
        if(range.last<first.blockNumber() || range.first>visibleEnd) continue;
        auto begin=document()->findBlockByNumber(range.first);
        auto end=document()->findBlockByNumber(range.last);
        if(!begin.isValid()||!end.isValid()) continue;
        // Clip long fences without forcing layout of every offscreen line.
        qreal top=range.first<first.blockNumber()?-12:
            blockBoundingGeometry(begin).translated(contentOffset()).top()-4;
        qreal bottom=viewport()->height()+12;
        if(range.last<=visibleEnd){
            bottom=blockBoundingGeometry(end).translated(contentOffset()).bottom()+4;
            bottom-=paper->extra.value(range.last);
            if(!end.next().isValid()) bottom-=document()->documentMargin();
        }
        QRectF box(inset,top,viewport()->width()-2*inset,bottom-top);
        if(!box.intersects(viewport()->rect())) continue;
        // The native edit control has already painted selection, caret and glyphs.
        // Lift the black paper to panel gray, preserving bright glyphs and selection.
        painter.setCompositionMode(light?QPainter::CompositionMode_Multiply:QPainter::CompositionMode_Lighten);
        painter.setPen(Qt::NoPen);
        painter.setBrush(theme::ink(QColor("#141414"),light));
        painter.drawRoundedRect(box,6,6);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        painter.setBrush(Qt::NoBrush);
        auto border=styles.value(appearance::Inline).color;
        if(!border.isValid()) border=theme::ink(QColor(appearance::specs[appearance::Inline].color),light);
        painter.setPen(QPen(border,1));
        painter.drawRoundedRect(box,6,6);
    }
    painter.restore();
}
void Editor::drawBreak(QPainter& painter,const QTextBlock& b,QPointF origin){
    if(!b.next().isValid()||!b.layout()->preeditAreaText().isEmpty()) return;
    const auto text=b.text();
    const auto next=b.next();
    const bool inCode=b.previous().userState()>0 || b.userState()>0;
    // A blank separator belongs to the preceding paragraph. There is no
    // separate symbol for its second newline, even when its source is selected.
    if(!highlight->sourceMode&&!inCode&&text.trimmed().isEmpty()) return;
    const bool paragraph=b.userState()<=0&&next.next().isValid()&&next.text().trimmed().isEmpty();
    const bool manual=!paragraph&&!inCode&&manualBreak(text);
    const auto it=previews.constFind(b.blockNumber());
    auto layout=b.layout();
    if(it!=previews.cend()){
        // A rendered table, formula or diagram has no visible source lines.
        if(it->first!=it->last||!it->rich) return;
        auto last=it->rich->lastBlock();
        layout=last.layout();
        origin+=QPointF(document()->documentMargin(),0)+layout->position();
    }
    if(!layout||layout->lineCount()==0) return;
    const auto line=layout->lineAt(layout->lineCount()-1);
    painter.save();
    painter.setPen(light?QColor("#537598"):QColor("#839cb8"));
    QFont face("Segoe UI");
    int size=qBound(11,qRound(fontMetrics().height()*.73),22);
    face.setPixelSize(size);
    painter.setFont(face);
    const auto rect=line.naturalTextRect().translated(origin);
    qreal right=rect.right();
    if(manual&&text.endsWith("  ")&&layout==b.layout()){
        int end=text.size();
        while(end>0&&text[end-1]==' ') --end;
        if(end>=line.textStart()) right=origin.x()+line.cursorToX(end);
    }
    const qreal x=qMin(right+3,viewport()->width()-size-1.);
    const qreal y=rect.center().y();
    if(paragraph||manual){
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(x,y);
        painter.scale(size/16.,size/16.);
        painter.setPen(QPen(painter.pen().color(),1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if(paragraph||text.endsWith("  ")){
            painter.drawPolyline(QPolygonF{{13,-5},{13,2},{2,2},{5,-1}});
            painter.drawLine(2,2,5,5);
        } else {
            painter.drawPolyline(QPolygonF{{6,-6},{6,6},{2,2}});
            painter.drawLine(6,6,10,2);
        }
    } else {
        painter.drawText(QRectF(x,y-size,size,2*size),Qt::AlignVCenter|Qt::AlignLeft,"¶");
    }
    painter.restore();
}
void Editor::drawQuotes(QPainter& g){
    if(highlight->sourceMode) return;
    g.save();
    g.setPen(Qt::NoPen);
    g.setBrush(theme::ink(QColor("#5aa4ae"),light));
    for(auto b=firstVisibleBlock();b.isValid();b=b.next()){
        auto box=blockBoundingGeometry(b).translated(contentOffset());
        if(box.top()>=viewport()->height()) break;
        if(b.userState()>0||b.previous().userState()>0||!quote.match(b.text()).hasMatch()) continue;
        auto it=previews.constFind(b.blockNumber());
        if(it!=previews.cend()&&!it->image.isNull()) continue;
        if(!b.next().isValid()) box.setBottom(box.bottom()-document()->documentMargin());
        int top=qRound(box.top()),bottom=qRound(box.bottom());
        g.drawRect(qRound(document()->documentMargin())-6,top,3,bottom-top);
    }
    g.restore();
}
static void codeBox(QPainter& g,const QTextBlock& b,int start,int length,QColor ink,QPointF origin){
    auto layout=b.layout();
    g.save();
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(QPen(ink,1));
    g.setBrush(Qt::NoBrush);
    for(int i=0;i<layout->lineCount();++i){
        auto line=layout->lineAt(i);
        int a=qMax(start,line.textStart()),z=qMin(start+length,line.textStart()+line.textLength());
        if(z<=a) continue;
        auto x=line.cursorToX(a),y=line.cursorToX(z);
        QRectF rect(origin+QPointF(qMin(x,y)-1,line.y()+.5),QSizeF(qAbs(y-x)+2,line.height()-1));
        g.drawRoundedRect(rect,3,3);
    }
    g.restore();
}
void Editor::paintEvent(QPaintEvent* event){
    // A queued repaint can precede the debounce timer. Never paint a frame
    // with stale block numbers or the whole document exposed as source.
    if(dirtyProjection&&!handlingIme) project();
    QPlainTextEdit::paintEvent(event);
    QPainter g(viewport());
    QSet<int> painted;
    auto c=textCursor();
    for(auto b=firstVisibleBlock();b.isValid();b=b.next()){
        auto r=blockBoundingGeometry(b).translated(contentOffset());
        if(r.top()>viewport()->height()) break;
        auto it=previews.constFind(b.blockNumber());
        if(it==previews.cend()){
            paintInline(g,b,r.topLeft());
            for(const auto& run:b.layout()->formats())
                if(run.format.boolProperty(QTextFormat::UserProperty))
                    codeBox(g,b,run.start,run.length,run.format.foreground().color(),r.topLeft());
            continue;
        }
        if(painted.contains(it->first)) continue;
        auto begin=document()->findBlockByNumber(it->first);
        auto end=document()->findBlockByNumber(it->last);
        if(!begin.isValid()||!end.isValid()||
           (c.hasSelection()&&c.selectionStart()<end.position()+end.length()&&c.selectionEnd()>=begin.position())) continue;
        painted.insert(it->first);
        auto top=blockBoundingGeometry(begin).translated(contentOffset()).top();
        auto bottom=blockBoundingGeometry(end).translated(contentOffset()).bottom();

        g.save();
        g.setClipRect(QRectF(0,top,viewport()->width(),bottom-top),Qt::IntersectClip);
        if(backdrop&&!backdrop->image.isNull()) backdrop->paint(g,viewport(),3);
        else g.fillRect(viewport()->rect(),palette().base());
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        if(it->rich){
            if(auto table=richTable(it->rich.get())){
                auto r=cellRect(table,0,0).translated(document()->documentMargin(),top);
                r.setLeft(document()->documentMargin());
                r.setWidth(it->rich->documentLayout()->frameBoundingRect(table).width());
                g.save();
                g.setClipRect(r,Qt::IntersectClip);
                if(backdrop&&!backdrop->image.isNull()){
                    backdrop->prepare(window()->size(),4);
                    g.drawImage(-viewport()->mapTo(window(),QPoint()),backdrop->frost);
                }
                g.fillRect(r,light?QColor(255,255,255,50):QColor(128,128,128,38));
                g.restore();
            }
            g.translate(document()->documentMargin(),top);
            it->rich->drawContents(&g);
            for(auto block=it->rich->begin();block.isValid();block=block.next()){
                for(auto fragment=block.begin();!fragment.atEnd();++fragment){
                    auto f=fragment.fragment();
                    auto fmt=f.charFormat();
                    if(fmt.anchorHref()=="camellia:inline")
                        codeBox(g,block,f.position()-block.position(),f.length(),fmt.foreground().color(),
                                it->rich->documentLayout()->blockBoundingRect(block).topLeft());
                }
            }
        } else {
            auto size=it->image.deviceIndependentSize();
            double x=qMax(10.,(viewport()->width()-size.width())/2.);
            g.drawImage(QPointF(x,top),it->image);
        }
        g.restore();
    }
    drawFrames(g);
    drawQuotes(g);
    if(showBreaks){
        for(auto b=firstVisibleBlock();b.isValid();b=b.next()){
            const auto origin=blockBoundingGeometry(b).translated(contentOffset()).topLeft();
            if(origin.y()>viewport()->height()) break;
            drawBreak(g,b,origin);
        }
    }
}
void Editor::mousePressEvent(QMouseEvent* event){
    if(event->button()==Qt::LeftButton){
        closeCell();
        auto hit=cursorForPosition(event->pos());
        auto it=previews.constFind(hit.blockNumber());
        if(!isReadOnly()&&it!=previews.cend()&&it->rich&&event->modifiers()==Qt::NoModifier){
            auto first=document()->findBlockByNumber(it->first);
            if(auto table=richTable(it->rich.get());table&&first.text().contains('|')&&it->last>it->first){
                auto local=event->position()-QPointF(document()->documentMargin(),blockBoundingGeometry(first).translated(contentOffset()).top());
                auto tc=table->cellAt(it->rich->documentLayout()->hitTest(local,Qt::FuzzyHit));
                if(tc.isValid()){openCell(it->first,tc.row(),tc.column());return;}
            }
        }
        if(!isReadOnly()&&!highlight->sourceMode&&it!=previews.cend()&&it->rich&&
           it->first==it->last&&event->modifiers()==Qt::NoModifier){
            auto block=hit.block();
            auto marker=task.match(block.text());
            auto top=blockBoundingGeometry(block).translated(contentOffset()).top();
            // A rendered equation and its TeX source rarely have the same
            // width. Test the rich layout before the plain-text cursor lookup.
            QPointF local=event->position()-QPointF(document()->documentMargin(),top);
            int offset=it->rich->documentLayout()->hitTest(local,Qt::ExactHit);
            if(offset>=0&&offset<it->rich->characterCount()-1){
                QTextCursor rich(it->rich.get());
                rich.setPosition(offset);
                rich.movePosition(QTextCursor::NextCharacter,QTextCursor::KeepAnchor);
                auto id=rich.charFormat().toImageFormat().name();
                if(id.startsWith("math:")){
                    int at=id.section(':',1,1).toInt();
                    if(at>=0&&at<block.length()){
                        QTextCursor inside(block);
                        inside.setPosition(block.position()+at);
                        setTextCursor(inside);project();event->accept();return;
                    }
                }
            }
            QRectF box(document()->documentMargin()-2,top,19,it->rich->size().height());
            if(marker.hasMatch()&&box.contains(event->position())&&
               textCursor().block()!=block){
                QTextCursor edit(block);
                edit.setPosition(block.position()+marker.capturedStart(1));
                edit.movePosition(QTextCursor::NextCharacter,QTextCursor::KeepAnchor);
                edit.beginEditBlock();
                edit.insertText(marker.captured(1)==" "?"x":" ");
                edit.endEditBlock();
                project();
                event->accept();
                return;
            }
        }
        if(it!=previews.cend()&&it->first!=it->last&&!it->rich){
            auto b=document()->findBlockByNumber(it->first+1);
            if(b.isValid()&&!(event->modifiers()&Qt::ShiftModifier)){
                setTextCursor(QTextCursor(b));
                project();
                return;
            }
        }
    }
    QPlainTextEdit::mousePressEvent(event);
    schedule();
}

void Editor::previewScript(int line){
    if(scriptResults.remove(line)){project();return;}
    if(findChild<QProcess*>("scriptWorker")) return;
    auto script=scripts.value(line);
    if(script.isEmpty()) return;
    auto process=new QProcess(this);
    process->setObjectName("scriptWorker");
    auto revision=document()->revision();
    auto report=[this,line,revision,process](bool ok){
        process->deleteLater();
        if(document()->revision()!=revision||!scripts.contains(line)) return;
        auto result=process->readAllStandardOutput();
        if(ok&&!result.isEmpty()&&result.size()<=65536){
            // Sanitize once before parsing markup. No local resources from scripts.
            auto safe=mdhtml::fragment(QString::fromUtf8(result),[](QString){return QString();});
            scriptResults[line]=safe;
        }else scriptResults[line]="<p>预览失败，脚本超时、没有输出或使用了不支持的接口。</p>";
        project();
    };
    connect(process,&QProcess::finished,this,[report](int code,QProcess::ExitStatus status){report(!code&&status==QProcess::NormalExit);});
    connect(process,&QProcess::errorOccurred,this,[report](auto e){if(e==QProcess::FailedToStart) report(false);});
    QTimer::singleShot(2500,process,[process]{if(process->state()!=QProcess::NotRunning) process->kill();});
    process->start(QCoreApplication::applicationDirPath()+"/camelliaScript.exe",QStringList{});
    process->write(script.toUtf8());process->closeWriteChannel();
}
