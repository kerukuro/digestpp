/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_SHAKE_HPP
#define DIGESTPP_PROVIDERS_SHAKE_HPP

#include <stdexcept>

#include "../../detail/functions.hpp"
#include "../../detail/absorb_data.hpp"
#include "sha3_provider.hpp"
#include <array>
#include <algorithm>

namespace digestpp
{

namespace detail
{

namespace shake_functions
{
	static inline size_t left_encode(uint64_t num, unsigned char* buf)
	{
		// first, calculate length (1..8 bytes for uint64_t)
		unsigned char n = 1;
		uint64_t tmp = num;
		for (unsigned char k = 0; k < 7 && (tmp >>= 8); ++k)
			++n;
		buf[0] = n;
		for (unsigned char i = 0; i < n; ++i)
			buf[i + 1] = static_cast<unsigned char>(num >> (8 * (n - 1 - i)));
		return static_cast<size_t>(n) + 1;
	}

	static inline size_t right_encode(uint64_t num, unsigned char* buf, bool k12)
	{
		// first, calculate length (0..8 bytes for uint64_t)
		unsigned char n = k12 ? (num ? 1 : 0) : 1;
		uint64_t tmp = num;
		for (unsigned char k = 0; k < 7 && (tmp >>= 8); ++k)
			++n;
		for (unsigned char i = 0; i < n; ++i)
			buf[i] = static_cast<unsigned char>(num >> (8 * (n - 1 - i)));
		buf[n] = n;
		return static_cast<size_t>(n) + 1;
	}

} // namespace shake_functions


template<size_t B, int R>
class shake_provider
{
public:
	static const bool is_xof = true;

	shake_provider()
	{
		static_assert(B == 128 || B == 256, "SHAKE only supports 128 and 256 bits");
	}

	~shake_provider()
	{
		clear();
	}

	inline void set_function_name(const std::string& function_name)
	{
		zero_memory(N);
		N = function_name;
	}

	inline void set_customization(const std::string& customization)
	{
		zero_memory(S);
		S = customization;
	}

	inline void init()
	{
		zero_memory(A);
		pos = 0;
		total = 0;
		squeezing = false;
		suffix = 0;

		if (!N.empty() || !S.empty())
		{
			unsigned char buf[1024];
			size_t r = rate / 8;
			size_t len = shake_functions::left_encode(r, buf);
			uint64_t encoded_len = len;
			update(buf, len);
			len = shake_functions::left_encode(static_cast<uint64_t>(N.length()) * 8, buf);
			encoded_len += len;
			update(buf, len);
			if (!N.empty())
				update(reinterpret_cast<const unsigned char*>(N.data()), N.length());
			len = shake_functions::left_encode(static_cast<uint64_t>(S.length()) * 8, buf);
			update(buf, len);
			encoded_len += len;
			if (!S.empty())
				update(reinterpret_cast<const unsigned char*>(S.data()), S.length());
			encoded_len += static_cast<uint64_t>(S.length()) + N.length();

			size_t rem = static_cast<size_t>(encoded_len % r);
			if (rem)
			{
				len = r - rem;
				memset(buf, 0, len);
				update(buf, len);
			}
			zero_memory(buf, sizeof(buf));
		}
	}

	inline void update(const unsigned char* data, size_t len)
	{
		if (squeezing)
			throw std::runtime_error("cannot absorb after squeeze");
		detail::absorb_bytes(data, len, rate / 8, rate / 8, m.data(), pos, total,
			[this](const unsigned char* data, size_t len) { sha3_functions::transform<R>(data, len, A.data(), rate); });
	}

	inline void set_suffix(unsigned char s)
	{
		suffix = s;
	}

	inline void squeeze(unsigned char* hash, size_t hs)
	{
		if (!hs)
			return;
		size_t r = rate / 8;
		size_t processed = 0;
		if (!squeezing)
		{
			m[pos++] = suffix ? suffix : N.empty() && S.empty() ? 0x1F : 0x04;
			if (r != pos)
				memset(&m[pos], 0, r - pos);
			m[r - 1] |= 0x80;
			sha3_functions::transform<R>(m.data(), 1, A.data(), rate);
			squeezing = true;
			pos = 0;
		}
		else if (pos < r)
		{
			size_t to_copy = std::min(hs, r - pos);
			store_le_bytes(hash, A.data(), pos, to_copy);
			processed += to_copy;
			pos += to_copy;
		}
		else if (pos == r)
		{
			sha3_functions::transform<R>(A.data());
		}
		while (processed < hs)
		{
			if (processed)
				sha3_functions::transform<R>(A.data());
			pos = std::min(hs - processed, r);
			store_le_bytes(hash + processed, A.data(), 0, pos);
			processed += pos;
		}
	}

	inline void clear()
	{
		zero_memory(A);
		zero_memory(m);
		zero_memory(N);
		zero_memory(S);
		N.clear();
		S.clear();
	}

private:
	std::array<uint64_t, 25> A;
	std::array<unsigned char, 168> m;
	std::string N;
	std::string S;
	const size_t rate = B == 128 ? 1344 : 1088;
	size_t pos;
	size_t total;
	bool squeezing;
	unsigned char suffix;
};

} // namespace detail

} // namespace digestpp

#endif // DIGESTPP_PROVIDERS_SHAKE_HPP
