/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#ifndef DIGESTPP_FILEHASHER_HASHER_APP_HPP
#define DIGESTPP_FILEHASHER_HASHER_APP_HPP

#include "cli.hpp"

#include <iosfwd>
#include <string_view>

namespace filehasher
{

// Execute filehasher with validated CLI options using explicit I/O streams.
// Returns process exit code: 0 (success), 1 (runtime/check error), 2 (CLI/usage error).
int execute(
	const cli_options& opts,
	std::string_view program_name,
	std::istream& stdin_stream,
	std::ostream& stdout_stream,
	std::ostream& stderr_stream);

// Convenience overload using standard streams (std::cin, std::cout, std::cerr).
int execute(const cli_options& opts, std::string_view program_name);

} // namespace filehasher

#endif // DIGESTPP_FILEHASHER_HASHER_APP_HPP
