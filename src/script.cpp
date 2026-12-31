// Explicit, one-shot preview only. No QObject, browser, file or network APIs
// are installed into the JS global object. Return markup, never executable UI.
#include <QCoreApplication>
#include <QJSEngine>
#include <QFile>
#ifdef _WIN32
#include <qt_windows.h>
#else
#include <sys/resource.h>
#endif

static QByteArray preview(const QByteArray &script)
{
	QJSEngine js;
	auto result = js.evaluate(QString::fromUtf8(R"js(
const nodes=Object.create(null);
const escapeText=s=>String(s).replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;");
function element(tag) {
  return {tag,innerHTML:"",children:[],style:{},
    appendChild(child){this.children.push(child);return child;},
    append(...a){for(const x of a)this.appendChild(x);},
    setAttribute(k,v){if(k==="id") nodes[v]=this;},
    set textContent(v){this.innerHTML=escapeText(v);this.children=[];},
    set innerText(v){this.textContent=v;},
    insertRow(){return this.appendChild(element("tr"));},
    insertCell(){return this.appendChild(element("td"));}
  };
}
const document={body:element("div"),createElement:element,createTextNode:s=>String(s),
  getElementById(id){return nodes[id]||(nodes[id]=element("div"));},
  querySelector(sel){return this.getElementById(sel.replace(/^#/,""));},
  write(s){this.body.innerHTML+=s;}};
function serialize(n){
  if(typeof n!=="object") return escapeText(n);
  const body=n.innerHTML+n.children.map(serialize).join("");
  return "<"+n.tag+">"+body+"</"+n.tag+">";
}
function preview(){
  return [document.body,...Object.values(nodes)].map(n=>{
    const a=n.children.map(serialize);
    const body=n.innerHTML+a.join("");
    if(!body)return "";
    if(/^\s*<tr\b/i.test(body))return "<table>"+body+"</table>";
    if(a.length>1&&n.children.every(x=>x.tag==="div")){
      let s="<table>";
      for(let i=0;i<a.length;i+=5)
        s+="<tr>"+a.slice(i,i+5).map(v=>"<td>"+v.replace(/<\/span>\s*<span/g,"</span><br><span")+"</td>").join("")+"</tr>";
      return s+"</table>";
    }
    return body;
  }).join("");
}
)js") + QString::fromUtf8(script) +
							  "\n;preview();");
	if (result.isError())
	{
		qWarning() << result.toString();
		return {};
	}
	auto html = result;
	if (html.isError() || !html.isString())
		return {};
	auto data = html.toString().toUtf8();
	if (data.isEmpty() || data.size() > 65536)
		return {};
	return data;
}

#ifdef CAM_OHOS
#include "channel.h"
#include <AbilityKit/native_child_process.h>
#include <unistd.h>

// The native child is short-lived and receives no file paths or application objects.
extern "C" __attribute__((visibility("default"))) void CamelliaPreview(NativeChildProcess_Args args)
{
	auto channel = args.fdList.head;
	if (!channel || !channel->fdName || qstrcmp(channel->fdName, "camellia") != 0) return;
	int fd = channel->fd;
	QByteArray input;
	QDeadlineTimer timeout(2500);
	if (!harmony::message(fd, input, false, timeout)) return;
	qputenv("QV4_FORCE_INTERPRETER", "1");
	int argc = 1;
	char name[] = "camelliaScript";
	char *argv[] = {name, nullptr};
	QCoreApplication app(argc, argv);
	auto output = preview(input);
	harmony::message(fd, output, true, timeout);
	close(fd);
}
#else
int main(int argc, char **argv)
{
#ifdef _WIN32
	auto job = CreateJobObjectW(nullptr, nullptr);
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY | JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
	limits.ProcessMemoryLimit = 128 * 1024 * 1024;
	limits.BasicLimitInformation.ActiveProcessLimit = 1;
	if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits) ||
		!AssignProcessToJobObject(job, GetCurrentProcess()))
		return 2;
#else
	rlimit limit{512 * 1024 * 1024, 512 * 1024 * 1024};
	if (setrlimit(RLIMIT_AS, &limit))
		return 2;
#endif
	qputenv("QV4_FORCE_INTERPRETER", "1");
	QCoreApplication app(argc, argv);
	QFile in, out;
	if (!in.open(stdin, QIODevice::ReadOnly) || !out.open(stdout, QIODevice::WriteOnly))
		return 3;
	auto script = in.read(65537);
	if (script.size() > 65536)
		return 4;
	auto data = preview(script);
	if (data.isEmpty()) return 7;
	return out.write(data) == data.size() ? 0 : 8;
}

#endif
