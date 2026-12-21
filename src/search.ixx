module;
#include <QtWidgets/QtWidgets>
#include <md4c.h>

export module cam.ui:search;
export import :tex_marks;

export {
// Keep offsets into the original UTF-16 document even when delimiters are skipped.
struct SearchText {
    QString text;
    QVector<int> offsets;
    static SearchText visible(const QString& source){
        auto bytes=texmarks::normalize(source).toUtf8();
        struct Sink {
            SearchText result;
            const char* next;
            const char* end;
            int position=0;
            bool code=false;
            bool boundary=false;
        } sink{{},bytes.constData(),bytes.constData()+bytes.size()};
        MD_PARSER parser{};
        parser.flags=MD_DIALECT_GITHUB|MD_FLAG_LATEXMATHSPANS|MD_FLAG_NOHTML;
        parser.enter_block=[](MD_BLOCKTYPE block,void*,void* ptr){
            auto& s=*static_cast<Sink*>(ptr);
            if(block==MD_BLOCK_CODE) s.code=true;
            s.boundary=true;return 0;
        };
        parser.leave_block=[](MD_BLOCKTYPE block,void*,void* ptr){
            auto& s=*static_cast<Sink*>(ptr);
            if(block==MD_BLOCK_CODE) s.code=false;
            s.boundary=true;return 0;
        };
        parser.enter_span=[](MD_SPANTYPE,void*,void*){return 0;};
        parser.leave_span=parser.enter_span;
        parser.text=[](MD_TEXTTYPE type,const char* data,MD_SIZE n,void* ptr){
            auto& s=*static_cast<Sink*>(ptr);
            if(type==MD_TEXT_BR||type==MD_TEXT_SOFTBR){s.boundary=true;return 0;}
            // Synthetic whitespace from MD4C has no source address.
            auto addr=quintptr(data);
            if(addr<quintptr(s.next)||addr>quintptr(s.end)||n>quintptr(s.end)-addr){
                s.boundary=true;return 0;
            }
            s.position+=QString::fromUtf8(s.next,data-s.next).size();
            auto run=QString::fromUtf8(data,n);
            if(s.boundary&&!s.result.text.isEmpty()){
                s.result.text+='\n';s.result.offsets.append(qMax(0,s.position-1));
            }
            s.boundary=false;
            for(int i=0;i<run.size();++i){
                if(!s.code&&type==MD_TEXT_NORMAL&&run[i]=='<'){
                    auto rest=QStringView(run).mid(i);
                    if(rest.startsWith(u"<u>",Qt::CaseInsensitive)){i+=2;continue;}
                    if(rest.startsWith(u"</u>",Qt::CaseInsensitive)){i+=3;continue;}
                }
                s.result.text+=run[i];s.result.offsets.append(s.position+i);
            }
            s.position+=run.size();s.next=data+n;
            return 0;
        };
        if(md_parse(bytes.constData(),bytes.size(),&parser,&sink)) return {source,{}};
        return std::move(sink.result);
    }
};
}
