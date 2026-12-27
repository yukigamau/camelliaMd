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
		void save(const std::filesystem::path &, std::wstring_view current);

	  private:
		std::string original;
		std::string newline = "\r\n";
		std::string encode(std::wstring_view) const;
	};
} // namespace cam
