module;
#define NOMINMAX
#include <filesystem>
#include <string>
#include <string_view>
#ifdef _WIN32
#include <windows.h>
#else
#include <iconv.h>
#include <climits>
#include <unistd.h>
#include <sys/stat.h>
#endif
#include <fstream>
#include <stdexcept>
#include <system_error>

module cam.document;
namespace cam
{
	namespace
	{
		constexpr std::string_view signature = "\xef\xbb\xbf";
		int length(size_t n)
		{
			if (n > INT_MAX)
				throw std::length_error("Document too large");
			return static_cast<int>(n);
		}
#ifdef _WIN32
		[[noreturn]] void fail(const char *reason)
		{
			throw std::system_error(GetLastError(), std::system_category(), reason);
		}
#endif
	} // namespace
#ifdef _WIN32
	static unsigned page(Encoding e)
	{
		switch (e)
		{
		case Encoding::GB18030:
			return 54936;
		case Encoding::GBK:
			return 936;
		case Encoding::Big5:
			return 950;
		case Encoding::Western:
			return 1252;
		default:
			return CP_UTF8;
		}
	}
#else
	static const char *page(Encoding e)
	{
		switch (e)
		{
		case Encoding::GB18030:
			return "GB18030";
		case Encoding::GBK:
			return "GBK";
		case Encoding::Big5:
			return "BIG5";
		case Encoding::Western:
			return "WINDOWS-1252";
		case Encoding::LE:
			return "UTF-16LE";
		case Encoding::BE:
			return "UTF-16BE";
		default:
			return "UTF-8";
		}
	}
	static std::string recode(std::string_view data, const char *from, const char *to)
	{
		std::string out(4 * data.size() + 4, 0);
#ifdef __OHOS__
		// ARM64 OHOS uses little-endian 32-bit wchar_t. Avoid the glibc-specific codec alias.
		static_assert(sizeof(wchar_t) == 4);
		if (std::string_view(to) == "WCHAR_T") to = "UTF-32LE";
		if (std::string_view(from) == "WCHAR_T") from = "UTF-32LE";
#endif
		auto cd = iconv_open(to, from);
		if (cd == (iconv_t)-1)
			throw std::runtime_error("Unsupported encoding");
		auto in = const_cast<char *>(data.data()), dst = out.data();
		size_t left = data.size(), room = out.size();
		auto status = iconv(cd, &in, &left, &dst, &room);
		iconv_close(cd);
		if (status == size_t(-1))
			throw std::runtime_error("Invalid encoding");
		out.resize(out.size() - room);
		return out;
	}
#endif
	Document Document::decode(std::string bytes, Encoding encoding)
	{
		Document d;
		d.original = std::move(bytes);
		std::string_view data(d.original);
		if (encoding == Encoding::Auto)
		{
			encoding = data.starts_with("\xff\xfe")	  ? Encoding::LE
					   : data.starts_with("\xfe\xff") ? Encoding::BE
													  : Encoding::Utf8;
		}
		if ((encoding == Encoding::Utf8 || encoding == Encoding::Utf8Bom) && data.starts_with(signature))
		{
			encoding = Encoding::Utf8Bom;
			data.remove_prefix(3);
		}
		d.encoding = encoding;
		if (data.empty())
			return d;
		std::wstring raw;
#ifdef _WIN32
		if (encoding == Encoding::LE || encoding == Encoding::BE)
		{
			if (data.size() % 2)
				throw std::runtime_error("Incomplete UTF-16");
			bool be = encoding == Encoding::BE;
			if (data.starts_with(be ? "\xfe\xff" : "\xff\xfe"))
				data.remove_prefix(2);
			for (size_t i = 0; i < data.size(); i += 2)
				raw += wchar_t((unsigned char)data[i + be] | ((unsigned char)data[i + !be] << 8));
			if (!raw.empty() && !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, raw.data(), length(raw.size()),
													 nullptr, 0, nullptr, nullptr))
				fail("Invalid UTF-16");
		}
		else
		{
			auto cp = page(encoding);
			int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, data.data(), length(data.size()), nullptr, 0);
			if (!n)
				fail("Invalid encoding");
			raw.resize(n);
			if (!MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, data.data(), length(data.size()), raw.data(), n))
				fail("Decode");
		}
#else
		if ((encoding == Encoding::LE && data.starts_with("\xff\xfe")) ||
			(encoding == Encoding::BE && data.starts_with("\xfe\xff")))
			data.remove_prefix(2);
		auto decoded = recode(data, page(encoding), "WCHAR_T");
		if (encoding == Encoding::LE || encoding == Encoding::BE)
			recode(decoded, "WCHAR_T", "UTF-8");
		raw.resize(decoded.size() / sizeof(wchar_t));
		decoded.copy(reinterpret_cast<char *>(raw.data()), decoded.size());
#endif
		auto first = raw.find_first_of(L"\r\n");
		if (first != raw.npos)
			d.newline = raw[first] == '\n' ? "\n" : raw.substr(first, 2) == L"\r\n" ? "\r\n" : "\r";
		d.text.reserve(raw.size());
		for (size_t i = 0; i < raw.size(); ++i)
		{
			if (raw[i] != '\r')
				d.text += raw[i];
			else
			{
				d.text += L'\n';
				if (i + 1 < raw.size() && raw[i + 1] == '\n')
					++i;
			}
		}
		return d;
	}
	Document Document::open(const std::filesystem::path &path, Encoding encoding)
	{
		std::ifstream in;
		in.exceptions(std::ios::failbit | std::ios::badbit);
		in.open(path, std::ios::binary | std::ios::ate);
		auto size = length(static_cast<size_t>(in.tellg()));
		std::string raw(size, 0);
		in.seekg(0);
		if (size)
			in.read(raw.data(), size);
		return decode(std::move(raw), encoding);
	}
	std::string Document::bytes(std::wstring_view current) const
	{
		if (current == text)
			return original;
		return encode(current);
	}
	std::string Document::encode(std::wstring_view current) const
	{
		std::wstring raw;
		for (auto c : current)
		{
			if (c == '\n')
				raw.append(newline.begin(), newline.end());
			else
				raw += c;
		}
#ifdef _WIN32
		if (encoding == Encoding::LE || encoding == Encoding::BE)
		{
			std::string result;
			auto write = [&](wchar_t c)
			{
				result += char(encoding == Encoding::LE ? c : c >> 8);
				result += char(encoding == Encoding::LE ? c >> 8 : c);
			};
			write(0xfeff);
			for (auto c : raw)
				write(c);
			return result;
		}
		std::string out(encoding == Encoding::Utf8Bom ? signature : std::string_view{});
		if (raw.empty())
			return out;
		auto cp = page(encoding);
		auto flags = cp == CP_UTF8 || cp == 54936 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS;
		auto count = length(raw.size());
		int n = WideCharToMultiByte(cp, flags, raw.data(), count, nullptr, 0, nullptr, nullptr);
		if (!n)
			fail("Encode");
		auto pos = out.size();
		out.resize(pos + n);
		if (!WideCharToMultiByte(cp, flags, raw.data(), count, out.data() + pos, n, nullptr, nullptr))
			fail("Encode");
		return out;
#else
		if (encoding == Encoding::LE || encoding == Encoding::BE)
			raw.insert(raw.begin(), 0xfeff);
		auto out = recode({reinterpret_cast<const char *>(raw.data()), raw.size() * sizeof(wchar_t)}, "WCHAR_T",
						  page(encoding));
		if (encoding == Encoding::Utf8Bom)
			out.insert(0, signature);
		return out;
#endif
	}
	void Document::convert(const std::filesystem::path &path, std::wstring_view current, Encoding target)
	{
		auto next = *this;
		next.encoding = target;
		next.original = next.encode(current);
		next.text = current;
		next.save(path, current);
		*this = std::move(next);
	}
	void Document::save(const std::filesystem::path &path, std::wstring_view current)
	{
		auto next = decode(bytes(current), encoding);
		if (next.text != current)
			throw std::runtime_error("Encoding cannot represent all characters");
		auto target = std::filesystem::absolute(path);
#ifdef _WIN32
		auto tmp = target;
		tmp += L".camellia-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
		HANDLE file = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
			fail("Create temporary file");
		try
		{
			DWORD written = 0;
			auto size = static_cast<DWORD>(length(next.original.size()));
			if (!WriteFile(file, next.original.data(), size, &written, nullptr))
				fail("Write file");
			if (written != size)
				throw std::runtime_error("Incomplete write");
			if (!FlushFileBuffers(file))
				fail("Flush file");
			CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
			if (!MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
				fail("Replace file");
		}
		catch (...)
		{
			if (file != INVALID_HANDLE_VALUE)
				CloseHandle(file);
			DeleteFileW(tmp.c_str());
			throw;
		}
#else
		auto tmp = target.string() + ".camellia-XXXXXX";
		int fd = mkstemp(tmp.data());
		if (fd < 0)
			throw std::system_error(errno, std::generic_category(), "Create temporary file");
		struct stat info{};
		bool ok = stat(target.c_str(), &info) != 0 || fchmod(fd, info.st_mode & 0777) == 0;
		for (size_t i = 0; ok && i < next.original.size();)
		{
			auto n = write(fd, next.original.data() + i, next.original.size() - i);
			if (n <= 0)
				ok = false;
			else
				i += n;
		}
		ok = ok && fsync(fd) == 0;
		if (close(fd) != 0 || !ok || rename(tmp.c_str(), target.c_str()) != 0)
		{
			auto error = errno;
			unlink(tmp.c_str());
			throw std::system_error(error, std::generic_category(), "Save file");
		}
#endif
		*this = std::move(next);
	}
} // namespace cam
