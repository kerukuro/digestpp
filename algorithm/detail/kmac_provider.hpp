/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_KMAC_HPP
#define DIGESTPP_PROVIDERS_KMAC_HPP

#include <stdexcept>

#include "shake_provider.hpp"
#include <type_traits>

namespace digestpp
{

namespace detail
{

namespace kmac_functions
{
	template<size_t B>
	inline void bytepad(const unsigned char* str, size_t str_len, std::string& res)
	{
		const size_t pad = B == 128 ? 168 : 136;
		unsigned char buf1[32];
		unsigned char buf2[32];
		size_t len1 = shake_functions::left_encode(pad, buf1);
		size_t len2 = shake_functions::left_encode(static_cast<uint64_t>(str_len) * 8, buf2);
		size_t total = len1 + len2 + str_len;
		size_t delta = pad - total % pad;
		if (delta == pad)
			delta = 0;
		zero_memory(res);
		res.reserve(total + delta);
		res.append(reinterpret_cast<const char*>(buf1), len1);
		res.append(reinterpret_cast<const char*>(buf2), len2);
		if (str_len)
			res.append(reinterpret_cast<const char*>(str), str_len);
		if (delta)
			res.append(delta, '\x00');
	}

	template<size_t B>
	inline std::string bytepad(const std::string& str)
	{
		std::string res;
		bytepad<B>(reinterpret_cast<const unsigned char*>(str.data()), str.size(), res);
		return res;
	}

} // namespace kmac_functions


template<size_t B, bool XOF, size_t HS = 0>
class kmac_provider
{
public:
	static const bool is_xof = XOF;

	template<bool xof=XOF, size_t hss=HS, typename std::enable_if<!xof && hss == 0>::type* = nullptr>
	kmac_provider(size_t hashsize) : hs(hashsize)
	{
		static_assert(B == 128 || B == 256, "KMAC only supports 128 and 256 bits");
		validate_hash_size(hashsize, SIZE_MAX);
	}

	template<bool xof=XOF, size_t hss=HS, typename std::enable_if<!xof && hss != 0>::type* = nullptr>
	kmac_provider() : hs(hss)
	{
		static_assert(B == 128 || B == 256, "KMAC only supports 128 and 256 bits");
		static_assert(hss % 8 == 0, "invalid hash size");
	}

	template<bool xof=XOF, typename std::enable_if<xof>::type* = nullptr>
	kmac_provider() : hs(0)
	{
		static_assert(B == 128 || B == 256, "KMAC only supports 128 and 256 bits");
	}

	~kmac_provider()
	{
		clear();
	}

	inline void set_key(const unsigned char* key, size_t key_len)
	{
		if (!key_len)
		{
			zero_memory(K);
			K.clear();
			return;
		}
		kmac_functions::bytepad<B>(key, key_len, K);
	}

	inline void set_key(const std::string& key)
	{
		set_key(reinterpret_cast<const unsigned char*>(key.data()), key.size());
	}

	inline void set_customization(const std::string& customization)
	{
		shake.set_customization(customization);
	}

	inline void init()
	{
		squeezing = false;
		shake.set_function_name("KMAC");
		shake.init();
		if (K.empty())
		{
			const size_t pad = B == 128 ? 168 : 136;
			unsigned char empty_key[pad] = {};
			size_t len = shake_functions::left_encode(pad, empty_key);
			shake_functions::left_encode(0, empty_key + len);
			update(empty_key, pad);
		}
		else
		{
			update(reinterpret_cast<const unsigned char*>(K.data()), K.length());
		}
	}

	inline void update(const unsigned char* data, size_t len)
	{
		if (squeezing)
			throw std::runtime_error("cannot absorb after squeeze");
		shake.update(data, len);
	}

	inline void squeeze(unsigned char* hash, size_t len)
	{
		if (!len)
			return;
		if (!squeezing)
		{
			unsigned char buf[32];
			size_t rlen = shake_functions::right_encode(!XOF ? static_cast<uint64_t>(len) * 8 : 0ULL, buf, false);
			update(buf, rlen);
			zero_memory(buf, sizeof(buf));
			squeezing = true;
		}
		shake.squeeze(hash, len);
	}

	inline void final(unsigned char* hash)
	{
		squeeze(hash, hs / 8);
	}

	inline void clear()
	{
		shake.clear();
		zero_memory(K);
		K.clear();
	}

	inline size_t hash_size() const
	{
		return hs;
	}

private:
	std::string K;
	size_t hs;
	bool squeezing;
	shake_provider<B, 24> shake;
};

} // namespace detail

} // namespace digestpp

#endif // DIGESTPP_PROVIDERS_KMAC_HPP
