module;
#include <md4c.h>
#include <string>
#include <string_view>
#include <vector>

#include <stdexcept>
#include <exception>
#include <limits>
module cam.markdown;
namespace cam
{
	namespace
	{
		struct Sink
		{
			std::vector<Event> events;
			std::string_view source;
			std::exception_ptr error;
			static int emit(void *data, Event::Kind kind, int type, const char *p = nullptr, MD_SIZE size = 0,
							unsigned level = 0, MD_ATTRIBUTE title = {}) noexcept
			{
				auto &sink = *static_cast<Sink *>(data);
				try
				{
					sink.events.push_back({kind, type, size ? std::string(p, size) : std::string{}, level});
					if (title.size)
						sink.events.back().title.assign(title.text, title.size);
					if (kind == Event::content && p && size)
					{
						auto offset = reinterpret_cast<size_t>(p) - reinterpret_cast<size_t>(sink.source.data());
						if (offset < sink.source.size() && size <= sink.source.size() - offset)
							sink.events.back().offset = offset;
					}
					return 0;
				}
				catch (...)
				{
					sink.error = std::current_exception();
					return 1;
				}
			}
		};
	} // namespace
	std::vector<Event> parse(std::string_view source, bool html)
	{
		if (source.size() > std::numeric_limits<MD_SIZE>::max())
			throw std::length_error("Markdown size");
		Sink sink;
		sink.source = source;
		MD_PARSER parser{};
		parser.flags = MD_DIALECT_GITHUB | MD_FLAG_LATEXMATHSPANS | (html ? 0 : MD_FLAG_NOHTML);
		parser.enter_block = [](MD_BLOCKTYPE type, void *detail, void *data)
		{
			if (type == MD_BLOCK_CODE)
			{
				auto lang = static_cast<MD_BLOCK_CODE_DETAIL *>(detail)->lang;
				return Sink::emit(data, Event::blockStart, type, lang.text, lang.size);
			}
			unsigned level = type == MD_BLOCK_H ? static_cast<MD_BLOCK_H_DETAIL *>(detail)->level : 0;
			if (type == MD_BLOCK_TH || type == MD_BLOCK_TD)
			{
				auto align = static_cast<MD_BLOCK_TD_DETAIL *>(detail)->align;
				const char *name = align == MD_ALIGN_RIGHT ? "right" : align == MD_ALIGN_CENTER ? "center" : "left";
				return Sink::emit(data, Event::blockStart, type, name, std::string_view(name).size());
			}
			return Sink::emit(data, Event::blockStart, type, nullptr, 0, level);
		};
		parser.leave_block = [](MD_BLOCKTYPE type, void *, void *data)
		{
			return Sink::emit(data, Event::blockEnd, type);
		};
		parser.enter_span = [](MD_SPANTYPE type, void *detail, void *data)
		{
			if (type == MD_SPAN_A || type == MD_SPAN_IMG)
			{
				auto attr = type == MD_SPAN_A ? static_cast<MD_SPAN_A_DETAIL *>(detail)->href
											  : static_cast<MD_SPAN_IMG_DETAIL *>(detail)->src;
				auto title = type == MD_SPAN_A ? static_cast<MD_SPAN_A_DETAIL *>(detail)->title
											   : static_cast<MD_SPAN_IMG_DETAIL *>(detail)->title;
				return Sink::emit(data, Event::spanStart, type, attr.text, attr.size, 0, title);
			}
			return Sink::emit(data, Event::spanStart, type);
		};
		parser.leave_span = [](MD_SPANTYPE type, void *, void *data)
		{
			return Sink::emit(data, Event::spanEnd, type);
		};
		parser.text = [](MD_TEXTTYPE type, const char *text, MD_SIZE size, void *data)
		{
			return Sink::emit(data, Event::content, type, text, size);
		};
		int status = md_parse(source.empty() ? "" : source.data(), static_cast<MD_SIZE>(source.size()), &parser, &sink);
		if (sink.error)
			std::rethrow_exception(sink.error);
		if (status)
			throw std::runtime_error("MD4C parse error");
		return std::move(sink.events);
	}
} // namespace cam
