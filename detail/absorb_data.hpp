/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_DETAIL_ABSORB_DATA_HPP
#define DIGESTPP_DETAIL_ABSORB_DATA_HPP

#include <cstddef>
#include <cstring>

namespace digestpp
{

namespace detail
{

// Accumulate data and call the transformation function for full blocks.
template<typename T, typename TF>
inline void absorb_bytes(const unsigned char* data, size_t len, size_t bs, size_t bschk,
		unsigned char* m, size_t& pos, T& total, TF transform)
{
	if (pos && len >= bschk - pos)
	{
		if (bs > pos)
		{
			size_t fill = bs - pos;
			memcpy(m + pos, data, fill);
			len -= fill;
			data += fill;
		}
		transform(m, 1);
		total += static_cast<T>(bs) * 8;
		pos = 0;
	}
	if (len >= bschk)
	{
		size_t blocks = (len - (bschk - bs)) / bs;
		size_t bytes = blocks * bs;
		transform(data, blocks);
		len -= bytes;
		data += bytes;
		total += static_cast<T>(bytes) * 8;
	}
	if (len)
	{
		memcpy(m + pos, data, len);
		pos += len;
	}
}


} // namespace detail

} // namespace digestpp

#endif // DIGESTPP_DETAIL_ABSORB_DATA_HPP