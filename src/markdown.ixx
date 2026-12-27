module;
#include <md4c.h>
#include <string>
#include <string_view>
#include <vector>
export module cam.markdown;
export namespace cam
{
	struct Event
	{
		enum Kind
		{
			blockStart,
			blockEnd,
			spanStart,
			spanEnd,
			content
		} kind;
		int type;
		std::string value; // UTF-8 text, link destination or fence language
		unsigned level = 0;
		size_t offset = std::string::npos;
		std::string title;
	};
	std::vector<Event> parse(std::string_view source, bool html = false);
} // namespace cam
