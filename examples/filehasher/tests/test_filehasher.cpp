/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#include "../src/algorithms.hpp"
#include "../src/cli.hpp"
#include "../src/glob.hpp"
#include "../src/hasher_app.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <ostream>
#include <print>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace
{

namespace fs = std::filesystem;

struct run_result
{
	int rc = 0;
	std::string out;
	std::string err;
};

run_result invoke(const std::vector<std::string>& cli_args, std::string_view stdin_bytes = {})
{
	std::vector<std::string> full_args;
	full_args.reserve(cli_args.size() + 1);
	full_args.emplace_back("filehasher");
	for (const auto& a : cli_args)
		full_args.push_back(a);

	std::istringstream in(std::string(stdin_bytes), std::ios::in | std::ios::binary);
	std::ostringstream out(std::ios::out | std::ios::binary);
	std::ostringstream err(std::ios::out | std::ios::binary);

	auto parsed = filehasher::parse_cli(full_args);
	if (!parsed)
	{
		std::println(err, "filehasher: {}", parsed.error());
		return run_result{2, out.str(), err.str()};
	}

	int rc = filehasher::execute(*parsed, "filehasher", in, out, err);
	return run_result{rc, out.str(), err.str()};
}

std::vector<std::string> split_lines(std::string_view text)
{
	std::vector<std::string> lines;
	size_t start = 0;
	while (start < text.size())
	{
		size_t nl = text.find('\n', start);
		std::string_view part = (nl == std::string_view::npos)
			? text.substr(start)
			: text.substr(start, nl - start);
		if (!part.empty() && part.back() == '\r')
			part.remove_suffix(1);
		if (!part.empty())
			lines.emplace_back(part);
		if (nl == std::string_view::npos)
			break;
		start = nl + 1;
	}
	return lines;
}

std::string normalize_slashes(std::string s)
{
	std::replace(s.begin(), s.end(), '\\', '/');
	return s;
}

std::string extract_gnu_path(std::string_view line)
{
	size_t pos = line.find("  ");
	if (pos == std::string_view::npos)
		return {};
	return normalize_slashes(std::string(line.substr(pos + 2)));
}

void write_bytes(const fs::path& p, std::string_view data)
{
	std::ofstream f(p, std::ios::out | std::ios::binary | std::ios::trunc);
	f.write(data.data(), static_cast<std::streamsize>(data.size()));
}

std::string read_bytes(const fs::path& p)
{
	std::ifstream f(p, std::ios::in | std::ios::binary);
	std::ostringstream ss;
	ss << f.rdbuf();
	return ss.str();
}

struct scoped_temp_workdir
{
	fs::path old_cwd;
	fs::path dir;

	scoped_temp_workdir()
	{
		old_cwd = fs::current_path();
		std::random_device rd;
		auto now = std::chrono::steady_clock::now().time_since_epoch().count();
		for (int attempt = 0; attempt < 100; ++attempt)
		{
			fs::path candidate = fs::temp_directory_path() /
				std::format("filehasher_test_{}_{}_{}", now, rd(), attempt);
			std::error_code ec;
			if (fs::create_directories(candidate, ec) && !ec)
			{
				dir = candidate;
				break;
			}
		}
		fs::current_path(dir);
	}

	~scoped_temp_workdir()
	{
		std::error_code ec;
		fs::current_path(old_cwd, ec);
		if (!dir.empty())
			fs::remove_all(dir, ec);
	}

	scoped_temp_workdir(const scoped_temp_workdir&) = delete;
	scoped_temp_workdir& operator=(const scoped_temp_workdir&) = delete;
};

} // namespace

int main()
{
	int failures = 0;
	auto check = [&](bool cond, std::string_view msg) {
		if (!cond)
		{
			++failures;
			std::println(stderr, "[FAIL] {}", msg);
		}
		else
		{
			std::println("[PASS] {}", msg);
		}
	};

	scoped_temp_workdir tmp;
	const fs::path& root = tmp.dir;

	// Create fixture directory tree
	write_bytes(root / "hello.txt", "Hello World");
	write_bytes(root / "empty.bin", "");
	write_bytes(root / "README", "extensionless file\n");
	write_bytes(root / "file with spaces.txt", "spaces ok");
	write_bytes(root / "photo (1).jpg", "parens ok");
	write_bytes(root / filehasher::path_from_utf8("тест_αβγ.txt"), "unicode ok");
	fs::create_directories(root / "sub" / "deep");
	write_bytes(root / "sub" / "a.txt", "nested a");
	write_bytes(root / "sub" / "b.log", "nested b");
	write_bytes(root / "sub" / "deep" / "c.txt", "deep c");
	fs::create_directories(root / "ignored_dir");
	write_bytes(root / "ignored_dir" / "skip.txt", "skip me");

	// Known NIST / RFC reference digests
	constexpr std::string_view kSha256Hello =
		"a591a6d40bf420404a011733cfb7b190d62c65bf0bcda32b57b277d9ad9f146e";
	constexpr std::string_view kMd5Hello =
		"b10a8db164e0754105b7a99be72e3fe5";
	constexpr std::string_view kSha3_256Hello =
		"e167f68d6563d75bb25f3aa49c29ef612d41352dc00606de7cbd630bb2665f51";
	constexpr std::string_view kBlake2b256Hello =
		"1dc01772ee0171f5f614c673e3c7fa1107a8cf727bdf5a6dadb379e93c0d1d00";
	constexpr std::string_view kBlake2bKeyedHello =
		"ff262e5dde996f772184f50e1e780ce4f5a632932eb534a6778d6f922b91fcbd";
	constexpr std::string_view kShake256Hello =
		"840d1ce81a4327840b54cb1d419907fd1f62359bad33656e058653d2e4172a43"
		"acc958dbec0cf0d473db458ce1c007aa6eb40eac92aa0e65202edb4d7feed378";
	constexpr std::string_view kSha256BinStdin =
		"f1fbac67d361d8e2cbd7985f010933a5a5c6b543313b2b4c493902f7b3709dc3";

	// 1. --help, --version, --list
	{
		auto r = invoke({"--help"});
		check(r.rc == 0 && r.out.find("Usage:") != std::string::npos, "--help exits 0 and prints usage");

		r = invoke({"--version"});
		check(r.rc == 0 && r.out.find("filehasher") != std::string::npos, "--version exits 0");

		r = invoke({"--list"});
		auto lines = split_lines(r.out);
		check(r.rc == 0 && lines.size() == 56, "--list prints all 54 algorithms");
	}

	// 2. CLI validation (exit code 2)
	{
		auto r = invoke({"hello.txt"});
		check(r.rc == 2 && r.err.find("-a") != std::string::npos, "missing -a exits with code 2");

		r = invoke({"-a", "no_such_algo", "hello.txt"});
		check(r.rc == 2, "unknown algorithm exits 2");

		r = invoke({"-a", "sha256", "-l", "512", "hello.txt"});
		check(r.rc == 2, "fixed-size algorithm rejects mismatched -l");

		r = invoke({"-a", "sha3", "-l", "128", "hello.txt"});
		check(r.rc == 2, "sha3 rejects invalid bit length 128");

		r = invoke({"-a", "sha256", "--key", "secret", "hello.txt"});
		check(r.rc == 2, "sha256 rejects unsupported --key");
	}

	// 3. Standard reference digests & parameter syntax
	{
		auto r = invoke({"-a", "sha256", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  hello.txt", kSha256Hello)},
			"sha256 file output matches reference");

		r = invoke({"-a", "md5", "-b", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{} *hello.txt", kMd5Hello)},
			"md5 -b binary marker matches reference");

		r = invoke({"-a", "sha3-256", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  hello.txt", kSha3_256Hello)},
			"sha3-256 shorthand matches reference");

		r = invoke({"-a", "sha3/256", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  hello.txt", kSha3_256Hello)},
			"sha3/256 slash notation matches reference");

		r = invoke({"-a", "sha3", "-l", "256", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  hello.txt", kSha3_256Hello)},
			"sha3 -l 256 matches reference");

		r = invoke({"-a", "blake2b/256", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  hello.txt", kBlake2b256Hello)},
			"blake2b/256 matches reference");

		r = invoke({"-a", "blake2b/256", "--key", "mykey", "--salt", "0123456789abcdef",
			"--personalization", "app1_person_1234", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  hello.txt", kBlake2bKeyedHello)},
			"blake2b keyed/salted/personalized matches reference");

		r = invoke({"-a", "blake2b/256", "--key", "hex:6d796b6579", "--salt", "0123456789abcdef",
			"--personalization", "app1_person_1234", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  hello.txt", kBlake2bKeyedHello)},
			"--key hex:... matches raw string");

		r = invoke({"-a", "shake256/512", "hello.txt"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  hello.txt", kShake256Hello)},
			"shake256/512 XOF matches reference");
	}

	// 4. Stdin hashing (implicit and explicit "-" with NUL/Ctrl-Z/CRLF binary bytes)
	{
		auto r = invoke({"-a", "sha256"}, "Hello World");
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  -", kSha256Hello)},
			"implicit stdin hashing works");

		const std::string bin_data("\x00\x1a\r\n\xff", 5);
		r = invoke({"-a", "sha256", "-"}, bin_data);
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{std::format("{}  -", kSha256BinStdin)},
			"binary stdin (with NUL, 0x1A, CRLF) works");
	}

	// 5. All 54 algorithms in --tag mode + single -c auto-detection round-trip without -a
	{
		auto algos = filehasher::list_algorithms();
		check(algos.size() == 54, "registry exposes all 54 algorithms");
		std::string all_tags;
		bool all_ok = true;
		for (const auto& info : algos)
		{
			auto r = invoke({"-a", std::string(info.name), "--tag", "hello.txt"});
			auto lines = split_lines(r.out);
			if (r.rc != 0 || lines.size() != 1)
			{
				all_ok = false;
				std::println(stderr, "  algorithm '{}' failed: rc={} err={}", info.name, r.rc, r.err);
			}
			else
			{
				all_tags += lines[0] + "\n";
			}
		}
		check(all_ok, "all 54 algorithms succeed in --tag mode");

		write_bytes(root / "all54.tags", all_tags);
		auto r = invoke({"-c", "all54.tags"});
		auto lines = split_lines(r.out);
		bool all_verified = (r.rc == 0 && lines.size() == 54);
		for (const auto& l : lines)
		{
			if (!l.ends_with(": OK"))
				all_verified = false;
		}
		check(all_verified, "-c auto-detects and verifies all 54 algorithms from BSD --tag file without -a");
	}

	// 6. Optional mixin parameters on KMAC, cSHAKE, Ascon-CXOF, ECHO, Skein
	{
		auto check_len64 = [&](std::vector<std::string> args, std::string_view label) {
			auto r = invoke(args);
			auto lines = split_lines(r.out);
			bool ok = (r.rc == 0 && lines.size() == 1 && lines[0].find("  ") == 64);
			check(ok, label);
		};
		check_len64({"-a", "kmac256/256", "--key", "secret", "hello.txt"}, "kmac256/256 --key works");
		check_len64({"-a", "cshake256/256", "--function-name", "fn", "--customization", "cust", "hello.txt"},
			"cshake256 --function-name --customization works");
		check_len64({"-a", "ascon_cxof/256", "--customization", "my-app", "hello.txt"},
			"ascon_cxof --customization works");
		check_len64({"-a", "echo/256", "--salt", "hex:000102030405060708090a0b0c0d0e0f", "hello.txt"},
			"echo --salt (16-byte hex) works");
		check_len64({"-a", "skein512/256", "--key", "k", "--personalization", "p", "--nonce", "n", "hello.txt"},
			"skein512 --key --personalization --nonce works");
		check_len64({"-a", "parallelhash128/256", "--block-size", "8", "--customization", "My Tagged Application", "hello.txt"},
			"parallelhash128 --block-size --customization works");
		check_len64({"-a", "parallelhash256_xof/256", "--block-size=16", "--customization", "xof-app", "hello.txt"},
			"parallelhash256_xof --block-size=16 --customization works");
		{
			auto r_zero = invoke({"-a", "parallelhash128/256", "--block-size", "0", "hello.txt"});
			check(r_zero.rc != 0, "--block-size 0 is rejected");
			auto r_bad = invoke({"-a", "sha256", "--block-size", "8", "hello.txt"});
			check(r_bad.rc != 0 && r_bad.err.find("--block-size") != std::string::npos,
				"--block-size on non-ParallelHash algorithm is rejected");
		}
		// BLAKE3 unkeyed, keyed, derive_key (--context), and rejection cases
		check_len64({"-a", "blake3", "hello.txt"}, "blake3 default 256-bit works");
		check_len64({"-a", "blake3", "--key", "whats the Elvish word for friend", "hello.txt"},
			"blake3 --key (32 bytes) works");
		check_len64({"-a", "blake3", "--context", "BLAKE3 2019-12-27 16:29:52 test vectors context", "hello.txt"},
			"blake3 --context works");
		{
			auto r_512 = invoke({"-a", "blake3/512", "hello.txt"});
			auto l_512 = split_lines(r_512.out);
			check(r_512.rc == 0 && l_512.size() == 1 && l_512[0].find("  ") == 128, "blake3/512 XOF works");
			auto r_badkey = invoke({"-a", "blake3", "--key", "short", "hello.txt"});
			check(r_badkey.rc != 0, "blake3 rejects non-32-byte --key");
			auto r_both = invoke({"-a", "blake3", "--key", "whats the Elvish word for friend",
				"--context", "ctx", "hello.txt"});
			check(r_both.rc != 0, "blake3 rejects simultaneous --key and --context");
			auto r_badctx = invoke({"-a", "sha256", "--context", "ctx", "hello.txt"});
			check(r_badctx.rc != 0 && r_badctx.err.find("--context") != std::string::npos,
				"--context on non-BLAKE3 algorithm is rejected");
		}
	}

	// 7. Check mode (-c), -o, CRLF, spaces, parens, --quiet, --status, --ignore-missing, -w, --strict
	{
		auto r = invoke({"-a", "sha256", "-o", "sums.sha256", "hello.txt", "file with spaces.txt", "photo (1).jpg"});
		check(r.rc == 0 && fs::exists(root / "sums.sha256"), "-o writes GNU checksum file");

		r = invoke({"-c", "sums.sha256"});
		check(r.rc == 1 && r.err.find("-a") != std::string::npos,
			"-c on GNU checksum file without -a fails with clear error");

		std::string sums_content = read_bytes(root / "sums.sha256");
		std::string crlf_content;
		for (char c : sums_content)
		{
			if (c == '\n') crlf_content += "\r\n";
			else crlf_content.push_back(c);
		}
		write_bytes(root / "sums_crlf.sha256", crlf_content);

		r = invoke({"-c", "-a", "sha256", "sums_crlf.sha256"});
		check(r.rc == 0 && split_lines(r.out).size() == 3,
			"-c verifies CRLF GNU checksum file with spaces & parens");

		r = invoke({"-c", "--quiet", "-a", "sha256", "sums.sha256"});
		check(r.rc == 0 && r.out.empty(), "-c --quiet produces empty stdout on success");

		r = invoke({"-a", "sha256", "--tag", "-o", "parens.tag", "photo (1).jpg"});
		check(r.rc == 0, "--tag writes filename containing parentheses");
		r = invoke({"-c", "parens.tag"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{"photo (1).jpg: OK"},
			"-c parses BSD --tag filename containing parentheses");

		write_bytes(root / "bad.sha256", std::string(64, '0') + "  hello.txt\n");
		r = invoke({"-c", "-a", "sha256", "bad.sha256"});
		check(r.rc == 1 && r.out.find("FAILED") != std::string::npos, "-c detects tampered checksum");
		r = invoke({"-c", "--status", "-a", "sha256", "bad.sha256"});
		check(r.rc == 1 && r.out.empty() && r.err.empty(), "-c --status suppresses all output on failure");

		write_bytes(root / "miss.sha256",
			std::format("{}  hello.txt\n{}  ghost.txt\n", kSha256Hello, kSha256Hello));
		r = invoke({"-c", "-a", "sha256", "miss.sha256"});
		check(r.rc == 1, "-c fails on missing file by default");
		r = invoke({"-c", "--ignore-missing", "-a", "sha256", "miss.sha256"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{"hello.txt: OK"},
			"-c --ignore-missing succeeds when remaining files verify");

		write_bytes(root / "malformed.sha256",
			std::format("garbage line here\n{}  hello.txt\n", kSha256Hello));
		r = invoke({"-c", "-w", "-a", "sha256", "malformed.sha256"});
		check(r.rc == 0 && r.err.find("improperly formatted") != std::string::npos,
			"-c -w warns on malformed line");
		r = invoke({"-c", "--strict", "-a", "sha256", "malformed.sha256"});
		check(r.rc == 1, "-c --strict fails on malformed line");
	}

	// 8. -z / --zero NUL-terminated records
	{
		auto r = invoke({"-a", "sha256", "-z", "hello.txt", "empty.bin"});
		size_t nul_count = static_cast<size_t>(std::count(r.out.begin(), r.out.end(), '\0'));
		check(r.rc == 0 && nul_count == 2 && !r.out.empty() && r.out.back() == '\0',
			"-z produces NUL-terminated records");
	}

	// 9. Directory without -r, recursive -r, --include/--exclude
	{
		auto r = invoke({"-a", "sha256", "sub"});
		check(r.rc == 1 && r.err.find("Is a directory") != std::string::npos,
			"directory without -r reports error");

		r = invoke({"-a", "sha256", "-r", "sub"});
		std::vector<std::string> rec_paths;
		for (const auto& l : split_lines(r.out))
			rec_paths.push_back(extract_gnu_path(l));
		check(r.rc == 0 && rec_paths == std::vector<std::string>{"sub/a.txt", "sub/b.log", "sub/deep/c.txt"},
			"-r recursively hashes sub/ in sorted order");

		r = invoke({"-a", "sha256", "-r", "--include", "*.txt", "--exclude", "ignored_dir", "."});
		std::vector<std::string> inc_paths;
		for (const auto& l : split_lines(r.out))
		{
			std::string p = extract_gnu_path(l);
			if (p.starts_with("./"))
				p.erase(0, 2);
			inc_paths.push_back(std::move(p));
		}
		auto has = [&](std::string_view target) {
			return std::find(inc_paths.begin(), inc_paths.end(), target) != inc_paths.end();
		};
		check(r.rc == 0 && has("sub/a.txt") && has("sub/deep/c.txt") && has("тест_αβγ.txt")
			&& !has("ignored_dir/skip.txt") && !has("sub/b.log"),
			"-r --include/--exclude filters correctly");
	}

	// 10. Native file masks / wildcards, Unicode round-trip, Windows *.* vs POSIX *.*
	{
		auto r = invoke({"-a", "sha256", "*.txt"});
		std::vector<std::string> txt_paths;
		for (const auto& l : split_lines(r.out))
			txt_paths.push_back(extract_gnu_path(l));
		check(r.rc == 0 && txt_paths == std::vector<std::string>{"file with spaces.txt", "hello.txt", "тест_αβγ.txt"},
			"native '*.txt' mask expands in cwd including Unicode");

		r = invoke({"-a", "sha256", "--tag", "-o", "unicode.tag", "тест_αβγ.txt"});
		check(r.rc == 0, "Unicode filename hashes cleanly with --tag");
		r = invoke({"-c", "unicode.tag"});
		check(r.rc == 0 && split_lines(r.out) == std::vector<std::string>{"тест_αβγ.txt: OK"},
			"Unicode filename verifies cleanly with -c");

		r = invoke({"-a", "sha256", "-r", "sub/*.txt"});
		std::vector<std::string> r_mask;
		for (const auto& l : split_lines(r.out))
			r_mask.push_back(extract_gnu_path(l));
		check(r.rc == 0 && r_mask == std::vector<std::string>{"sub/a.txt", "sub/deep/c.txt"},
			"native '-r sub/*.txt' finds nested matches");

		r = invoke({"-a", "sha256", "sub/**/*.txt"});
		std::vector<std::string> globstar;
		for (const auto& l : split_lines(r.out))
			globstar.push_back(extract_gnu_path(l));
		check(r.rc == 0 && globstar == std::vector<std::string>{"sub/a.txt", "sub/deep/c.txt"},
			"native 'sub/**/*.txt' globstar matches");

		r = invoke({"-a", "sha256", "*.*"});
		std::vector<std::string> sds;
		for (const auto& l : split_lines(r.out))
			sds.push_back(extract_gnu_path(l));
		bool has_readme = std::find(sds.begin(), sds.end(), "README") != sds.end();
		bool has_hello = std::find(sds.begin(), sds.end(), "hello.txt") != sds.end();
#ifdef _WIN32
		check(r.rc == 0 && has_readme && has_hello, "Windows '*.*' matches extensionless README too");
#else
		check(r.rc == 0 && !has_readme && has_hello, "POSIX '*.*' requires a dot");
#endif

		r = invoke({"-a", "sha256", "*.nonexistent"});
		check(r.rc == 1 && r.err.find("No matching files") != std::string::npos,
			"unmatched wildcard returns exit code 1");
	}

	// 11. Symlink loop protection (POSIX)
#ifndef _WIN32
	{
		std::error_code ec;
		fs::create_directory_symlink(root / "sub", root / "sub" / "loop", ec);
		if (!ec)
		{
			auto r = invoke({"-a", "sha256", "-r", "sub"});
			check(r.rc == 0 && split_lines(r.out).size() == 3, "-r ignores symlink loop without -L");
			r = invoke({"-a", "sha256", "-r", "-L", "sub"});
			check(r.rc == 0 && split_lines(r.out).size() == 3, "-r -L guards against infinite symlink loop");
		}
	}
#endif

	if (failures > 0)
	{
		std::println(stderr, "\n{} test(s) failed!", failures);
		return 1;
	}
	std::println("\nAll filehasher C++23 tests passed!");
	return 0;
}
