module;
#include <filesystem>
#include <string>
#include <string_view>

export module cam.document;
export namespace cam
{
	enum class Encoding
	{
		Auto,
		Utf8,
		Utf8Bom,
		LE,
		BE,
		GB18030,
		GBK,
		Big5,
		Western
	};
	struct EncodingChoice
	{
		Encoding codec;
		const char *label;
	};
	inline constexpr EncodingChoice encodingChoices[] = {
		{Encoding::Utf8, "UTF-8"}, {Encoding::Utf8Bom, "UTF-8 BOM"}, {Encoding::LE, "UTF-16 LE"},
		{Encoding::BE, "UTF-16 BE"}, {Encoding::GB18030, "GB18030"}, {Encoding::GBK, "GBK"},
		{Encoding::Big5, "Big5"}, {Encoding::Western, "Windows-1252"}};
	inline constexpr const char *encodingLabel(Encoding codec)
	{
		for (const auto &choice : encodingChoices)
			if (choice.codec == codec)
				return choice.label;
		return "";
	}

	struct Document
	{
		Encoding encoding = Encoding::Utf8;
		void convert(const std::filesystem::path &, std::wstring_view, Encoding);
		static Document decode(std::string bytes, Encoding = Encoding::Utf8);
		static Document open(const std::filesystem::path &, Encoding = Encoding::Auto);
		bool matchesDisk(const std::filesystem::path &file) const
		{
			return original == open(file, encoding).original;
		}
		std::wstring text;
		std::string bytes(std::wstring_view current) const;
		std::string bytesAs(std::wstring_view current, Encoding target) const
		{
			if (target == encoding)
				return bytes(current);
			auto copy = *this;
			copy.encoding = target;
			return copy.encode(current);
		}
		void save(const std::filesystem::path &, std::wstring_view current);

	  private:
		std::string original;
		std::string newline = "\r\n";
		std::string encode(std::wstring_view) const;
	};
} // namespace cam
