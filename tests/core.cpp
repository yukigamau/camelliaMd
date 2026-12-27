#include <filesystem>
#include <string>
#include <vector>
#include <md4c.h>
import cam.document;
import cam.markdown;
#include <md4c.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
#include <algorithm>
#include <iostream>
#include <fstream>
#include <stdexcept>
using namespace cam;
#define CHECK(expr)                                                                                                    \
	do                                                                                                                 \
	{                                                                                                                  \
		if (!(expr))                                                                                                   \
			throw std::runtime_error(#expr);                                                                           \
	} while (false)
template <class F> void mustFail(F f)
{
	try
	{
		f();
	}
	catch (const std::exception &)
	{
		return;
	}
	throw std::runtime_error("Expected failure");
}
int main(int argc, char **argv)
try
{
	CHECK(argc >= 2);
	std::string test(argv[1]);
	const std::string sample = "\xef\xbb\xbf标题🌺\r\n正文\n下一行\r结尾  ";
	if (test == "bytes")
	{
		for (auto s : {sample, std::string{}, std::string("\xef\xbb\xbf"), std::string("# 文本  \n\n")})
		{
			auto doc = Document::decode(s);
			CHECK(doc.bytes(doc.text) == s);
		}
		CHECK(Document::decode(sample).text == L"标题🌺\n正文\n下一行\n结尾  ");
	}
	else if (test == "edits")
	{
		CHECK(Document::decode(sample).bytes(L"新\n行") == "\xef\xbb\xbf新\r\n行");
		CHECK(Document::decode("a\n").bytes(L"新\n行") == "新\n行");
		CHECK(Document{}.bytes(L"🌺\n") == "🌺\r\n");
	}
	else if (test == "invalid")
	{
		mustFail(
			[]
			{
				Document::decode("\xff\xfe");
			});
		mustFail(
			[]
			{
				Document::decode("\xf0\x9f");
			});
		mustFail(
			[]
			{
				Document{}.bytes(std::wstring(1, 0xd800));
			});
	}
	else if (test == "file")
	{
		namespace fs = std::filesystem;
#ifdef _WIN32
		auto folder = fs::current_path() / (L"测试-" + std::to_wstring(GetCurrentProcessId()));
		CHECK(fs::create_directory(folder));
		auto path = folder / L"中文.md";
#else
		auto folder = fs::current_path() / ("测试-" + std::to_string(getpid()));
		CHECK(fs::create_directory(folder));
		auto path = folder / "中文.md";
#endif
		auto doc = Document::decode(sample);
		doc.save(path, doc.text);
		{
			std::ifstream raw(path, std::ios::binary);
			std::string onDisk(std::istreambuf_iterator<char>{raw}, {});
			CHECK(onDisk == sample);
		}
		auto saved = Document::open(path);
		CHECK(saved.bytes(saved.text) == sample);
#ifdef _WIN32
		auto lock = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
		CHECK(lock != INVALID_HANDLE_VALUE);
		mustFail(
			[&]
			{
				saved.save(path, L"不应写入");
			});
		CloseHandle(lock);
#endif
		CHECK(saved.text == doc.text);
		CHECK(Document::open(path).bytes(doc.text) == sample);
		saved.save(path, L"成功");
		CHECK(Document::open(path).text == L"成功");
		CHECK(fs::remove(path));
		CHECK(fs::remove(folder));
	}
	else if (test == "encoding")
	{
#ifdef _WIN32
		auto path = std::filesystem::current_path() / (L"codec-" + std::to_wstring(GetCurrentProcessId()) + L".md");
#else
		auto path = std::filesystem::current_path() / ("codec-" + std::to_string(getpid()) + ".md");
#endif
		auto doc = Document::decode("中文\n");
		for (auto e : {Encoding::GB18030, Encoding::GBK, Encoding::Big5, Encoding::LE, Encoding::BE, Encoding::Utf8Bom,
					   Encoding::Utf8})
		{
			doc.convert(path, L"中文\n", e);
			CHECK(doc.matchesDisk(path));
			CHECK(Document::open(path, e).text == L"中文\n");
		}
		mustFail(
			[&]
			{
				doc.convert(path, L"🌺", Encoding::GBK);
			});
		CHECK(doc.matchesDisk(path));
		CHECK(std::filesystem::remove(path));
	}
	else if (test == "sample")
	{
		CHECK(argc == 3);
		auto doc = Document::open(argv[2]);
		auto events = parse(doc.bytes(doc.text));
		std::vector<std::string> languages;
		int inlines = 0, displays = 0;
		for (const auto &e : events)
		{
			if (e.kind == Event::blockStart && e.type == MD_BLOCK_CODE)
				languages.push_back(e.value);
			if (e.kind == Event::spanStart && e.type == MD_SPAN_LATEXMATH)
				++inlines;
			if (e.kind == Event::spanStart && e.type == MD_SPAN_LATEXMATH_DISPLAY)
				++displays;
		}
		CHECK((languages == std::vector<std::string>{"mermaid", "cpp", "python", "javascript"}));
		CHECK(inlines == 1 && displays == 1);
	}
	else if (test == "markup")
	{
		auto events = parse("# 中文\n\n**abc** $x$ 和 $$y$$\n\n```mermaid\nflowchart LR\nA-->B\n```\n");
		auto has = [&](Event::Kind k, int type, std::string value = "")
		{
			return std::ranges::any_of(events,
									   [&](const Event &e)
									   {
										   return e.kind == k && e.type == type && (value.empty() || e.value == value);
									   });
		};
		CHECK(has(Event::blockStart, MD_BLOCK_H));
		CHECK(has(Event::spanStart, MD_SPAN_STRONG));
		CHECK(has(Event::spanStart, MD_SPAN_LATEXMATH));
		CHECK(has(Event::spanStart, MD_SPAN_LATEXMATH_DISPLAY));
		CHECK(has(Event::blockStart, MD_BLOCK_CODE, "mermaid"));
		CHECK(has(Event::content, MD_TEXT_NORMAL, "中文"));
		events = parse("前~~删除~~后 [引用][id]\n\n[id]: https://example.com \"标题\"\n");
		CHECK(has(Event::spanStart, MD_SPAN_DEL));
		CHECK(std::ranges::any_of(events,
								  [](const auto &e)
								  {
									  return e.type == MD_SPAN_A && e.title == "标题";
								  }));
		events = parse("|a|b|c|\n|---|:---:|---:|\n|1|2|3|\n");
		CHECK(has(Event::blockStart, MD_BLOCK_TH, "left"));
		CHECK(has(Event::blockStart, MD_BLOCK_TD, "center"));
		CHECK(has(Event::blockStart, MD_BLOCK_TD, "right"));
	}
	else
		return 2;
	return 0;
}
catch (const std::exception &e)
{
	std::cerr << e.what() << '\n';
	return 1;
}
