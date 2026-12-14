/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#include "cli.hpp"
#include "glob.hpp"
#include "hasher_app.hpp"

#include <filesystem>
#include <print>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace
{

int run_filehasher(const std::vector<std::string>& args)
{
	std::string prog = "filehasher";
	if (!args.empty() && !args[0].empty())
	{
		std::filesystem::path p = filehasher::path_from_utf8(args[0]);
		if (p.has_filename())
			prog = filehasher::path_to_utf8(p.filename());
	}

	auto parsed = filehasher::parse_cli(args);
	if (!parsed)
	{
		std::println(stderr, "{}: {}", prog, parsed.error());
		std::println(stderr, "Try '{} --help' for more information.", prog);
		return 2;
	}

	return filehasher::execute(*parsed, prog);
}

#ifdef _WIN32
std::string wide_to_utf8(const wchar_t* ws)
{
	if (!ws || !*ws)
		return {};
	int needed = WideCharToMultiByte(CP_UTF8, 0, ws, -1, nullptr, 0, nullptr, nullptr);
	if (needed <= 1)
		return {};
	std::string out(static_cast<size_t>(needed - 1), '\0');
	WideCharToMultiByte(CP_UTF8, 0, ws, -1, out.data(), needed, nullptr, nullptr);
	return out;
}
#endif

} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t* argv[])
{
	SetConsoleOutputCP(CP_UTF8);
	std::vector<std::string> args;
	args.reserve(static_cast<size_t>(argc));
	for (int i = 0; i < argc; ++i)
		args.push_back(wide_to_utf8(argv[i]));
	return run_filehasher(args);
}
#else
int main(int argc, char* argv[])
{
	std::vector<std::string> args;
	args.reserve(static_cast<size_t>(argc));
	for (int i = 0; i < argc; ++i)
		args.emplace_back(argv[i]);
	return run_filehasher(args);
}
#endif
