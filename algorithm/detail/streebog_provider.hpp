/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_STREEBOG_HPP
#define DIGESTPP_PROVIDERS_STREEBOG_HPP

#include "../../detail/functions.hpp"
#include "../../detail/absorb_data.hpp"
#include "../../detail/validate_hash_size.hpp"
#include "constants/streebog_constants.hpp"
#if defined(DIGESTPP_CONSTANT_TIME) && DIGESTPP_CONSTANT_TIME
#include "../../detail/ct_primitives.hpp"
#endif
#include <array>
#include <type_traits>

namespace digestpp
{

namespace detail
{

namespace streebog_functions
{
#if defined(DIGESTPP_CONSTANT_TIME) && DIGESTPP_CONSTANT_TIME

	// Clean-room bitsliced Streebog S-box pi (161 gates, {&, |, ^, ~} only).
	// Synthesized directly from RFC 6986 S-box algebra; released into public domain.
	static DIGESTPP_ALWAYS_INLINE void gf16_mul_tower_bs(
		uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3,
		uint64_t b0, uint64_t b1, uint64_t b2, uint64_t b3,
		uint64_t& c0, uint64_t& c1, uint64_t& c2, uint64_t& c3)
	{
		// F_{((2^2)^2)} in normal basis {alpha, alpha^2} x {1, beta}, beta^2 = beta + alpha (29 gates)
		const uint64_t p_mt = (a0 ^ a1) & (b0 ^ b1);
		const uint64_t p0 = (a0 & b0) ^ p_mt;
		const uint64_t p1 = (a1 & b1) ^ p_mt;
		const uint64_t sa0 = a0 ^ a2, sa1 = a1 ^ a3;
		const uint64_t sb0 = b0 ^ b2, sb1 = b1 ^ b3;
		const uint64_t q_mt = (sa0 ^ sa1) & (sb0 ^ sb1);
		const uint64_t q0 = (sa0 & sb0) ^ q_mt;
		const uint64_t q1 = (sa1 & sb1) ^ q_mt;
		// Fused * alpha in normal basis: alpha * (m0^mt, m1^mt) = (m1^mt, m0^m1)
		const uint64_t r_mt = (a2 ^ a3) & (b2 ^ b3);
		const uint64_t r_m0 = a2 & b2;
		const uint64_t r_m1 = a3 & b3;
		const uint64_t r0 = r_m1 ^ r_mt;
		const uint64_t r1 = r_m0 ^ r_m1;
		c0 = p0 ^ r0; c1 = p1 ^ r1;
		c2 = p0 ^ q0; c3 = p1 ^ q1;
	}

	static inline void streebog_pi_bs(uint64_t s[8])
	{
		const uint64_t x0 = s[0], x1 = s[1], x2 = s[2], x3 = s[3];
		const uint64_t x4 = s[4], x5 = s[5], x6 = s[6], x7 = s[7];
		// Input linear map alpha (9 XORs)
		const uint64_t a0 = x1 ^ x3;
		const uint64_t a1 = x4 ^ x7;
		const uint64_t a2 = x2 ^ x6;
		const uint64_t a3 = x7 ^ a0;
		const uint64_t a4 = x5 ^ a1;
		const uint64_t a5 = x2 ^ x5;
		const uint64_t a6 = a5 ^ x7;
		const uint64_t a7 = x0 ^ x6;
		const uint64_t a8 = a7 ^ a0;
		// 4-bit S-box I (14 gates)
		const uint64_t i0 = a1 & a4;
		const uint64_t i1 = a2 ^ i0;
		const uint64_t i2 = a3 & i1;
		const uint64_t i3 = a4 ^ i2;
		const uint64_t i4 = a1 & a3;
		const uint64_t i5 = a2 | i0;
		const uint64_t i6 = i4 ^ i5;
		const uint64_t i7 = i3 | i6;
		const uint64_t i8 = a4 & i3;
		const uint64_t i9 = a3 | i0;
		const uint64_t i10 = i8 ^ i9;
		const uint64_t i11 = a1 ^ a4;
		const uint64_t i12 = i11 ^ i1;
		const uint64_t i13 = i12 ^ i7;
		// 4-bit S-box nu0 (19 gates)
		const uint64_t n0_0 = a0 | a8;
		const uint64_t n0_1 = x3 | a0;
		const uint64_t n0_2 = a6 ^ n0_1;
		const uint64_t n0_3 = a8 | n0_2;
		const uint64_t n0_4 = x3 ^ n0_0;
		const uint64_t n0_5 = n0_3 ^ n0_4;
		const uint64_t n0_6 = a8 ^ n0_3;
		const uint64_t n0_7 = a0 ^ n0_4;
		const uint64_t n0_8 = a6 & n0_7;
		const uint64_t n0_9 = n0_2 | n0_8;
		const uint64_t n0_10 = n0_5 & n0_9;
		const uint64_t n0_11 = n0_8 ^ n0_10;
		const uint64_t n0_12 = n0_6 | n0_11;
		const uint64_t n0_13 = ~n0_12;
		const uint64_t n0_14 = a0 ^ n0_8;
		const uint64_t n0_15 = n0_14 ^ n0_13;
		const uint64_t n0_16 = a0 ^ a8;
		const uint64_t n0_17 = n0_16 ^ n0_2;
		const uint64_t n0_18 = n0_17 ^ n0_11;
		// First GF(16) tower multiplication (29 gates)
		uint64_t m1_0, m1_1, m1_2, m1_3;
		gf16_mul_tower_bs(x3, a6, a0, a8, i6, i13, i10, i3, m1_0, m1_1, m1_2, m1_3);
		// 4-bit S-box nu1 (11 gates)
		const uint64_t n1_0 = m1_1 & m1_2;
		const uint64_t n1_1 = m1_0 ^ m1_3;
		const uint64_t n1_2 = n1_0 ^ n1_1;
		const uint64_t n1_3 = ~n1_2;
		const uint64_t n1_4 = m1_1 & n1_2;
		const uint64_t n1_5 = m1_2 ^ n1_4;
		const uint64_t n1_6 = n1_1 | n1_3;
		const uint64_t n1_7 = m1_0 ^ n1_6;
		const uint64_t n1_8 = m1_2 | n1_1;
		const uint64_t n1_9 = m1_1 ^ n1_3;
		const uint64_t n1_10 = n1_9 ^ n1_8;
		// Folded zero-branch mux (12 gates)
		const uint64_t ind = ~((a1 | a2) | (a3 | a4));
		const uint64_t lo0 = (ind & n0_15) ^ n1_3;
		const uint64_t lo1 = (ind & n0_5) ^ n1_7;
		const uint64_t lo2 = (ind & n0_13) ^ n1_10;
		const uint64_t lo3 = (ind & n0_18) ^ n1_5;
		// 4-bit S-box phi (16 gates)
		const uint64_t p0 = lo0 | lo3;
		const uint64_t p1 = lo2 ^ p0;
		const uint64_t p2 = lo1 & p1;
		const uint64_t p3 = lo3 | p2;
		const uint64_t p4 = lo2 & p3;
		const uint64_t p5 = lo0 ^ p4;
		const uint64_t p6 = p1 ^ p5;
		const uint64_t p7 = lo0 | p6;
		const uint64_t p8 = p3 ^ p7;
		const uint64_t p9 = lo1 ^ p5;
		const uint64_t p10 = lo2 | p2;
		const uint64_t p11 = p9 & p10;
		const uint64_t p12 = p7 ^ p11;
		const uint64_t p13 = ~p2;
		const uint64_t p14 = p6 | p8;
		const uint64_t p15 = p13 ^ p14;
		// Second GF(16) tower multiplication (29 gates)
		uint64_t m2_0, m2_1, m2_2, m2_3;
		gf16_mul_tower_bs(a1, a2, a3, a4, p15, p8, p12, p6, m2_0, m2_1, m2_2, m2_3);
		// 4-bit S-box sigma (17 gates)
		const uint64_t sg0 = m2_1 & m2_2;
		const uint64_t sg1 = m2_3 ^ sg0;
		const uint64_t sg2 = m2_0 | sg1;
		const uint64_t sg3 = m2_2 ^ sg2;
		const uint64_t sg4 = m2_0 ^ sg3;
		const uint64_t sg5 = m2_1 ^ m2_2;
		const uint64_t sg6 = sg4 | sg5;
		const uint64_t sg7 = m2_3 | sg3;
		const uint64_t sg8 = sg5 & sg7;
		const uint64_t sg9 = sg6 ^ sg8;
		const uint64_t sg10 = ~sg9;
		const uint64_t sg11 = m2_3 ^ sg10;
		const uint64_t sg12 = m2_2 & sg11;
		const uint64_t sg13 = sg8 ^ sg12;
		const uint64_t sg14 = m2_1 ^ sg2;
		const uint64_t sg15 = sg14 ^ sg10;
		const uint64_t sg16 = sg15 ^ sg12;
		// Output linear map omega (5 XORs)
		const uint64_t o0 = sg13 ^ sg16;
		const uint64_t o1 = sg13 ^ lo3;
		const uint64_t o2 = sg11 ^ lo2;
		const uint64_t o3 = lo0 ^ lo3;
		const uint64_t o4 = o3 ^ o0;
		s[0] = sg4;
		s[1] = o1;
		s[2] = o2;
		s[3] = sg16;
		s[4] = o4;
		s[5] = lo1;
		s[6] = sg11;
		s[7] = o0;
	}

	static DIGESTPP_ALWAYS_INLINE uint64_t transpose_8x8_bits(uint64_t x)
	{
		uint64_t t = (x ^ (x >> 7)) & 0x00aa00aa00aa00aaull;
		x = x ^ t ^ (t << 7);
		t = (x ^ (x >> 14)) & 0x0000cccc0000ccccull;
		x = x ^ t ^ (t << 14);
		t = (x ^ (x >> 28)) & 0x00000000f0f0f0f0ull;
		return x ^ t ^ (t << 28);
	}

	static inline void ct_p_bs(uint64_t s[8])
	{
		s[0] = transpose_8x8_bits(s[0]);
		s[1] = transpose_8x8_bits(s[1]);
		s[2] = transpose_8x8_bits(s[2]);
		s[3] = transpose_8x8_bits(s[3]);
		s[4] = transpose_8x8_bits(s[4]);
		s[5] = transpose_8x8_bits(s[5]);
		s[6] = transpose_8x8_bits(s[6]);
		s[7] = transpose_8x8_bits(s[7]);
	}

	// Clean-room RNBP linear SLP for Streebog 64x64 matrix A (734 XORs for dual-state 16 words).
	static inline void ct_l_slp(const uint32_t x[64], uint32_t y[64])
	{
		const uint32_t t0 = x[16] ^ x[46];
		const uint32_t t1 = x[30] ^ x[39];
		const uint32_t t2 = x[17] ^ x[47];
		const uint32_t t3 = x[19] ^ x[42];
		const uint32_t t4 = x[8] ^ x[62];
		const uint32_t t5 = x[33] ^ x[63];
		const uint32_t t6 = x[35] ^ x[57];
		const uint32_t t7 = x[5] ^ x[52];
		const uint32_t t8 = x[4] ^ x[31];
		const uint32_t t9 = x[6] ^ x[53];
		const uint32_t t10 = x[2] ^ x[29];
		const uint32_t t11 = x[9] ^ x[56];
		const uint32_t t12 = x[22] ^ x[36];
		const uint32_t t13 = x[1] ^ x[45];
		const uint32_t t14 = x[7] ^ x[54];
		const uint32_t t15 = x[24] ^ x[43];
		const uint32_t t16 = x[15] ^ x[28];
		const uint32_t t17 = x[14] ^ x[37];
		const uint32_t t18 = x[23] ^ x[32];
		const uint32_t t19 = x[3] ^ x[44];
		const uint32_t t20 = x[40] ^ x[61];
		const uint32_t t21 = x[38] ^ x[60];
		const uint32_t t22 = x[13] ^ x[20];
		const uint32_t t23 = x[0] ^ x[59];
		const uint32_t t24 = x[10] ^ x[34];
		const uint32_t t25 = x[18] ^ x[41];
		const uint32_t t26 = x[11] ^ x[49];
		const uint32_t t27 = x[21] ^ x[25];
		const uint32_t t28 = x[48] ^ x[50];
		const uint32_t t29 = x[51] ^ t2;
		const uint32_t t30 = x[27] ^ x[58];
		const uint32_t t31 = t0 ^ t7;
		const uint32_t t32 = x[60] ^ t1;
		const uint32_t t33 = x[9] ^ x[12];
		const uint32_t t34 = x[16] ^ x[26];
		const uint32_t t35 = x[55] ^ t6;
		const uint32_t t36 = x[0] ^ x[48];
		const uint32_t t37 = t5 ^ t11;
		const uint32_t t38 = t4 ^ t18;
		const uint32_t t39 = x[7] ^ x[14];
		const uint32_t t40 = x[8] ^ t12;
		const uint32_t t41 = x[55] ^ t20;
		const uint32_t t42 = x[4] ^ t13;
		const uint32_t t43 = x[1] ^ t3;
		const uint32_t t44 = x[12] ^ x[47];
		const uint32_t t45 = x[31] ^ t10;
		const uint32_t t46 = x[20] ^ t15;
		const uint32_t t47 = t19 ^ t27;
		const uint32_t t48 = t0 ^ t9;
		const uint32_t t49 = x[13] ^ x[36];
		const uint32_t t50 = x[35] ^ x[37];
		const uint32_t t51 = x[41] ^ x[53];
		const uint32_t t52 = t12 ^ t21;
		const uint32_t t53 = x[19] ^ x[40];
		const uint32_t t54 = x[11] ^ t8;
		const uint32_t t55 = x[2] ^ t16;
		const uint32_t t56 = x[39] ^ x[49];
		const uint32_t t57 = x[51] ^ x[59];
		const uint32_t t58 = t4 ^ t14;
		const uint32_t t59 = x[56] ^ t24;
		const uint32_t t60 = t3 ^ t5;
		const uint32_t t61 = x[12] ^ x[18];
		const uint32_t t62 = t15 ^ t22;
		const uint32_t t63 = x[17] ^ x[62];
		const uint32_t t64 = x[25] ^ t41;
		const uint32_t t65 = x[11] ^ t1;
		const uint32_t t66 = x[15] ^ x[45];
		const uint32_t t67 = x[42] ^ x[54];
		const uint32_t t68 = x[23] ^ t17;
		const uint32_t t69 = x[21] ^ t9;
		const uint32_t t70 = x[32] ^ x[55];
		const uint32_t t71 = x[38] ^ t22;
		const uint32_t t72 = x[52] ^ t29;
		const uint32_t t73 = x[29] ^ t30;
		const uint32_t t74 = x[33] ^ t26;
		const uint32_t t75 = x[58] ^ t27;
		const uint32_t t76 = x[28] ^ x[34];
		const uint32_t t77 = x[44] ^ t49;
		const uint32_t t78 = x[10] ^ t2;
		const uint32_t t79 = t31 ^ t32;
		const uint32_t t80 = x[43] ^ t19;
		const uint32_t t81 = x[26] ^ t28;
		const uint32_t t82 = x[57] ^ t11;
		const uint32_t t83 = t7 ^ t14;
		const uint32_t t84 = x[63] ^ t26;
		const uint32_t t85 = x[34] ^ t66;
		const uint32_t t86 = x[3] ^ x[30];
		const uint32_t t87 = x[61] ^ t30;
		const uint32_t t88 = t10 ^ t23;
		const uint32_t t89 = t18 ^ t25;
		const uint32_t t90 = x[5] ^ t37;
		const uint32_t t91 = x[3] ^ x[50];
		const uint32_t t92 = x[53] ^ t23;
		const uint32_t t93 = x[46] ^ x[54];
		const uint32_t t94 = x[6] ^ t17;
		const uint32_t t95 = x[22] ^ t20;
		const uint32_t t96 = x[22] ^ x[24];
		const uint32_t t97 = x[8] ^ t33;
		const uint32_t t98 = t2 ^ t35;
		const uint32_t t99 = t59 ^ t98;
		const uint32_t t100 = x[32] ^ t47;
		const uint32_t t101 = t21 ^ t45;
		const uint32_t t102 = x[51] ^ t60;
		const uint32_t t103 = t10 ^ t48;
		const uint32_t t104 = x[56] ^ t61;
		const uint32_t t105 = x[19] ^ x[28];
		const uint32_t t106 = t3 ^ t69;
		const uint32_t t107 = x[8] ^ t25;
		const uint32_t t108 = x[27] ^ t43;
		const uint32_t t109 = t29 ^ t53;
		const uint32_t t110 = t52 ^ t81;
		const uint32_t t111 = x[26] ^ t65;
		const uint32_t t112 = x[48] ^ x[58];
		const uint32_t t113 = t26 ^ t40;
		const uint32_t t114 = x[18] ^ t42;
		const uint32_t t115 = x[0] ^ t72;
		const uint32_t t116 = x[10] ^ t17;
		const uint32_t t117 = x[59] ^ t15;
		const uint32_t t118 = x[1] ^ t16;
		const uint32_t t119 = x[17] ^ t95;
		const uint32_t t120 = x[60] ^ t6;
		const uint32_t t121 = x[29] ^ x[61];
		const uint32_t t122 = x[9] ^ x[42];
		const uint32_t t123 = x[37] ^ t38;
		const uint32_t t124 = x[46] ^ t56;
		const uint32_t t125 = x[23] ^ t75;
		const uint32_t t126 = x[5] ^ x[6];
		const uint32_t t127 = x[39] ^ t4;
		const uint32_t t128 = x[50] ^ t16;
		const uint32_t t129 = x[12] ^ x[46];
		const uint32_t t130 = t36 ^ t54;
		const uint32_t t131 = x[23] ^ x[38];
		const uint32_t t132 = t57 ^ t87;
		const uint32_t t133 = x[36] ^ x[57];
		const uint32_t t134 = x[24] ^ x[48];
		const uint32_t t135 = x[43] ^ t0;
		const uint32_t t136 = x[7] ^ t6;
		const uint32_t t137 = x[14] ^ x[44];
		const uint32_t t138 = t8 ^ t28;
		const uint32_t t139 = x[2] ^ t14;
		const uint32_t t140 = x[40] ^ t6;
		const uint32_t t141 = x[21] ^ t44;
		const uint32_t t142 = x[18] ^ x[31];
		const uint32_t t143 = x[27] ^ t36;
		const uint32_t t144 = t51 ^ t58;
		const uint32_t t145 = t8 ^ t100;
		const uint32_t t146 = t13 ^ t102;
		const uint32_t t147 = x[4] ^ t19;
		const uint32_t t148 = t56 ^ t104;
		const uint32_t t149 = t46 ^ t85;
		const uint32_t t150 = x[63] ^ t101;
		const uint32_t t151 = t78 ^ t150;
		const uint32_t t152 = t64 ^ t108;
		const uint32_t t153 = t39 ^ t86;
		const uint32_t t154 = x[33] ^ t68;
		const uint32_t t155 = x[35] ^ t58;
		const uint32_t t156 = t61 ^ t155;
		const uint32_t t157 = t44 ^ t126;
		const uint32_t t158 = x[31] ^ t24;
		const uint32_t t159 = t8 ^ t115;
		const uint32_t t160 = t84 ^ t103;
		const uint32_t t161 = x[28] ^ t43;
		const uint32_t t162 = x[28] ^ t92;
		const uint32_t t163 = x[10] ^ x[57];
		const uint32_t t164 = t28 ^ t83;
		const uint32_t t165 = x[33] ^ t106;
		const uint32_t t166 = t34 ^ t91;
		const uint32_t t167 = x[58] ^ x[62];
		const uint32_t t168 = t1 ^ t46;
		const uint32_t t169 = t9 ^ t93;
		const uint32_t t170 = t70 ^ t169;
		const uint32_t t171 = x[30] ^ t31;
		const uint32_t t172 = x[50] ^ t171;
		const uint32_t t173 = t52 ^ t80;
		const uint32_t t174 = t33 ^ t63;
		const uint32_t t175 = t5 ^ t7;
		const uint32_t t176 = t34 ^ t64;
		const uint32_t t177 = t9 ^ t73;
		const uint32_t t178 = x[15] ^ t46;
		const uint32_t t179 = x[36] ^ t117;
		const uint32_t t180 = t54 ^ t55;
		const uint32_t t181 = x[47] ^ t24;
		const uint32_t t182 = x[36] ^ t71;
		const uint32_t t183 = t32 ^ t51;
		const uint32_t t184 = x[19] ^ t97;
		const uint32_t t185 = x[32] ^ t116;
		const uint32_t t186 = x[34] ^ x[52];
		const uint32_t t187 = x[56] ^ t132;
		const uint32_t t188 = t21 ^ t187;
		const uint32_t t189 = x[45] ^ t123;
		const uint32_t t190 = x[39] ^ t120;
		const uint32_t t191 = x[47] ^ t48;
		const uint32_t t192 = t139 ^ t191;
		const uint32_t t193 = x[5] ^ t30;
		const uint32_t t194 = t33 ^ t38;
		const uint32_t t195 = t50 ^ t194;
		const uint32_t t196 = x[41] ^ t138;
		const uint32_t t197 = t129 ^ t136;
		const uint32_t t198 = t50 ^ t125;
		const uint32_t t199 = x[31] ^ t110;
		const uint32_t t200 = x[62] ^ t90;
		const uint32_t t201 = x[61] ^ t10;
		const uint32_t t202 = x[38] ^ x[63];
		const uint32_t t203 = t82 ^ t89;
		const uint32_t t204 = t39 ^ t76;
		const uint32_t t205 = x[47] ^ t88;
		const uint32_t t206 = x[14] ^ x[20];
		const uint32_t t207 = t8 ^ t31;
		const uint32_t t208 = x[49] ^ t53;
		const uint32_t t209 = t13 ^ t18;
		const uint32_t t210 = x[25] ^ t29;
		const uint32_t t211 = x[41] ^ t1;
		const uint32_t t212 = x[20] ^ t24;
		const uint32_t t213 = x[1] ^ t212;
		const uint32_t t214 = x[16] ^ t67;
		const uint32_t t215 = t70 ^ t214;
		const uint32_t t216 = t5 ^ t62;
		const uint32_t t217 = t20 ^ t114;
		const uint32_t t218 = x[51] ^ t1;
		const uint32_t t219 = x[47] ^ t83;
		const uint32_t t220 = x[37] ^ x[61];
		const uint32_t t221 = t42 ^ t128;
		const uint32_t t222 = x[16] ^ t32;
		const uint32_t t223 = t12 ^ t55;
		const uint32_t t224 = x[46] ^ t74;
		const uint32_t t225 = t137 ^ t224;
		const uint32_t t226 = t63 ^ t134;
		const uint32_t t227 = x[30] ^ t226;
		const uint32_t t228 = x[41] ^ t3;
		const uint32_t t229 = x[17] ^ t127;
		const uint32_t t230 = x[26] ^ t0;
		const uint32_t t231 = t25 ^ t230;
		const uint32_t t232 = t14 ^ t68;
		const uint32_t t233 = x[15] ^ x[25];
		const uint32_t t234 = x[26] ^ t37;
		const uint32_t t235 = x[13] ^ t234;
		const uint32_t t236 = x[27] ^ t31;
		const uint32_t t237 = x[21] ^ x[43];
		const uint32_t t238 = x[17] ^ t40;
		const uint32_t t239 = x[58] ^ t11;
		const uint32_t t240 = x[37] ^ t76;
		const uint32_t t241 = t57 ^ t140;
		const uint32_t t242 = x[53] ^ t35;
		const uint32_t t243 = x[52] ^ t142;
		const uint32_t t244 = x[19] ^ x[51];
		const uint32_t t245 = x[44] ^ x[62];
		const uint32_t t246 = x[2] ^ t143;
		const uint32_t t247 = x[10] ^ t246;
		const uint32_t t248 = x[22] ^ t94;
		const uint32_t t249 = x[21] ^ t248;
		const uint32_t t250 = x[35] ^ x[49];
		const uint32_t t251 = t36 ^ t99;
		const uint32_t t252 = t144 ^ t145;
		const uint32_t t253 = t251 ^ t252;
		const uint32_t t254 = t20 ^ t69;
		const uint32_t t255 = t151 ^ t153;
		const uint32_t t256 = t179 ^ t254;
		const uint32_t t257 = t255 ^ t256;
		const uint32_t t258 = t7 ^ t101;
		const uint32_t t259 = t127 ^ t146;
		const uint32_t t260 = t170 ^ t258;
		const uint32_t t261 = t259 ^ t260;
		const uint32_t t262 = t23 ^ t77;
		const uint32_t t263 = t124 ^ t157;
		const uint32_t t264 = t161 ^ t198;
		const uint32_t t265 = t262 ^ t263;
		const uint32_t t266 = t264 ^ t265;
		const uint32_t t267 = x[7] ^ t13;
		const uint32_t t268 = t62 ^ t94;
		const uint32_t t269 = t110 ^ t205;
		const uint32_t t270 = t267 ^ t268;
		const uint32_t t271 = t269 ^ t270;
		const uint32_t t272 = x[17] ^ t117;
		const uint32_t t273 = t144 ^ t152;
		const uint32_t t274 = t199 ^ t225;
		const uint32_t t275 = t272 ^ t273;
		const uint32_t t276 = t274 ^ t275;
		const uint32_t t277 = x[9] ^ x[44];
		const uint32_t t278 = t87 ^ t149;
		const uint32_t t279 = t159 ^ t160;
		const uint32_t t280 = t277 ^ t278;
		const uint32_t t281 = t279 ^ t280;
		const uint32_t t282 = t13 ^ t78;
		const uint32_t t283 = t100 ^ t156;
		const uint32_t t284 = t162 ^ t172;
		const uint32_t t285 = t282 ^ t283;
		const uint32_t t286 = t284 ^ t285;
		const uint32_t t287 = t11 ^ t72;
		const uint32_t t288 = t77 ^ t111;
		const uint32_t t289 = t156 ^ t158;
		const uint32_t t290 = t287 ^ t288;
		const uint32_t t291 = t289 ^ t290;
		const uint32_t t292 = x[3] ^ t37;
		const uint32_t t293 = t41 ^ t168;
		const uint32_t t294 = t186 ^ t192;
		const uint32_t t295 = t292 ^ t293;
		const uint32_t t296 = t294 ^ t295;
		const uint32_t t297 = t103 ^ t109;
		const uint32_t t298 = t128 ^ t147;
		const uint32_t t299 = t148 ^ t154;
		const uint32_t t300 = t297 ^ t298;
		const uint32_t t301 = t299 ^ t300;
		const uint32_t t302 = x[40] ^ x[45];
		const uint32_t t303 = t60 ^ t99;
		const uint32_t t304 = t111 ^ t147;
		const uint32_t t305 = t249 ^ t302;
		const uint32_t t306 = t303 ^ t304;
		const uint32_t t307 = t305 ^ t306;
		const uint32_t t308 = t12 ^ t25;
		const uint32_t t309 = t130 ^ t131;
		const uint32_t t310 = t149 ^ t193;
		const uint32_t t311 = t197 ^ t308;
		const uint32_t t312 = t309 ^ t310;
		const uint32_t t313 = t311 ^ t312;
		const uint32_t t314 = x[41] ^ t71;
		const uint32_t t315 = t99 ^ t165;
		const uint32_t t316 = t166 ^ t167;
		const uint32_t t317 = t180 ^ t314;
		const uint32_t t318 = t315 ^ t316;
		const uint32_t t319 = t317 ^ t318;
		const uint32_t t320 = x[39] ^ t35;
		const uint32_t t321 = t121 ^ t162;
		const uint32_t t322 = t173 ^ t174;
		const uint32_t t323 = t175 ^ t320;
		const uint32_t t324 = t321 ^ t322;
		const uint32_t t325 = t323 ^ t324;
		const uint32_t t326 = t4 ^ t50;
		const uint32_t t327 = t180 ^ t186;
		const uint32_t t328 = t188 ^ t215;
		const uint32_t t329 = t237 ^ t326;
		const uint32_t t330 = t327 ^ t328;
		const uint32_t t331 = t329 ^ t330;
		const uint32_t t332 = x[40] ^ x[56];
		const uint32_t t333 = t126 ^ t216;
		const uint32_t t334 = t229 ^ t231;
		const uint32_t t335 = t247 ^ t332;
		const uint32_t t336 = t333 ^ t334;
		const uint32_t t337 = t335 ^ t336;
		const uint32_t t338 = x[5] ^ t3;
		const uint32_t t339 = t8 ^ t174;
		const uint32_t t340 = t176 ^ t202;
		const uint32_t t341 = t209 ^ t338;
		const uint32_t t342 = t339 ^ t340;
		const uint32_t t343 = t341 ^ t342;
		const uint32_t t344 = t34 ^ t35;
		const uint32_t t345 = t67 ^ t90;
		const uint32_t t346 = t112 ^ t113;
		const uint32_t t347 = t114 ^ t344;
		const uint32_t t348 = t345 ^ t346;
		const uint32_t t349 = t347 ^ t348;
		const uint32_t t350 = t47 ^ t179;
		const uint32_t t351 = t192 ^ t193;
		const uint32_t t352 = t195 ^ t196;
		const uint32_t t353 = t208 ^ t350;
		const uint32_t t354 = t351 ^ t352;
		const uint32_t t355 = t353 ^ t354;
		const uint32_t t356 = t62 ^ t63;
		const uint32_t t357 = t65 ^ t105;
		const uint32_t t358 = t166 ^ t201;
		const uint32_t t359 = t203 ^ t356;
		const uint32_t t360 = t357 ^ t358;
		const uint32_t t361 = t359 ^ t360;
		const uint32_t t362 = t73 ^ t102;
		const uint32_t t363 = t104 ^ t145;
		const uint32_t t364 = t163 ^ t206;
		const uint32_t t365 = t227 ^ t362;
		const uint32_t t366 = t363 ^ t364;
		const uint32_t t367 = t365 ^ t366;
		const uint32_t t368 = x[8] ^ x[16];
		const uint32_t t369 = x[22] ^ t16;
		const uint32_t t370 = t148 ^ t151;
		const uint32_t t371 = t152 ^ t368;
		const uint32_t t372 = t369 ^ t370;
		const uint32_t t373 = t371 ^ t372;
		const uint32_t t374 = x[35] ^ t3;
		const uint32_t t375 = t49 ^ t55;
		const uint32_t t376 = t134 ^ t153;
		const uint32_t t377 = t157 ^ t188;
		const uint32_t t378 = t374 ^ t375;
		const uint32_t t379 = t376 ^ t377;
		const uint32_t t380 = t378 ^ t379;
		const uint32_t t381 = x[46] ^ x[53];
		const uint32_t t382 = t42 ^ t55;
		const uint32_t t383 = t60 ^ t119;
		const uint32_t t384 = t168 ^ t195;
		const uint32_t t385 = t381 ^ t382;
		const uint32_t t386 = t383 ^ t384;
		const uint32_t t387 = t385 ^ t386;
		const uint32_t t388 = x[54] ^ t45;
		const uint32_t t389 = t47 ^ t89;
		const uint32_t t390 = t135 ^ t181;
		const uint32_t t391 = t182 ^ t200;
		const uint32_t t392 = t388 ^ t389;
		const uint32_t t393 = t390 ^ t391;
		const uint32_t t394 = t392 ^ t393;
		const uint32_t t395 = t4 ^ t16;
		const uint32_t t396 = t39 ^ t79;
		const uint32_t t397 = t80 ^ t81;
		const uint32_t t398 = t146 ^ t163;
		const uint32_t t399 = t395 ^ t396;
		const uint32_t t400 = t397 ^ t398;
		const uint32_t t401 = t399 ^ t400;
		const uint32_t t402 = t51 ^ t74;
		const uint32_t t403 = t93 ^ t112;
		const uint32_t t404 = t118 ^ t182;
		const uint32_t t405 = t184 ^ t185;
		const uint32_t t406 = t402 ^ t403;
		const uint32_t t407 = t404 ^ t405;
		const uint32_t t408 = t406 ^ t407;
		const uint32_t t409 = x[26] ^ t67;
		const uint32_t t410 = t91 ^ t132;
		const uint32_t t411 = t133 ^ t154;
		const uint32_t t412 = t183 ^ t213;
		const uint32_t t413 = t409 ^ t410;
		const uint32_t t414 = t411 ^ t412;
		const uint32_t t415 = t413 ^ t414;
		const uint32_t t416 = t89 ^ t92;
		const uint32_t t417 = t202 ^ t218;
		const uint32_t t418 = t219 ^ t220;
		const uint32_t t419 = t221 ^ t245;
		const uint32_t t420 = t416 ^ t417;
		const uint32_t t421 = t418 ^ t419;
		const uint32_t t422 = t420 ^ t421;
		const uint32_t t423 = t70 ^ t106;
		const uint32_t t424 = t107 ^ t206;
		const uint32_t t425 = t207 ^ t218;
		const uint32_t t426 = t239 ^ t250;
		const uint32_t t427 = t423 ^ t424;
		const uint32_t t428 = t425 ^ t426;
		const uint32_t t429 = t427 ^ t428;
		const uint32_t t430 = x[31] ^ x[59];
		const uint32_t t431 = t40 ^ t78;
		const uint32_t t432 = t82 ^ t164;
		const uint32_t t433 = t165 ^ t178;
		const uint32_t t434 = t430 ^ t431;
		const uint32_t t435 = t432 ^ t433;
		const uint32_t t436 = t434 ^ t435;
		const uint32_t t437 = x[7] ^ t22;
		const uint32_t t438 = t23 ^ t66;
		const uint32_t t439 = t116 ^ t176;
		const uint32_t t440 = t177 ^ t238;
		const uint32_t t441 = t437 ^ t438;
		const uint32_t t442 = t439 ^ t440;
		const uint32_t t443 = t441 ^ t442;
		const uint32_t t444 = x[28] ^ x[29];
		const uint32_t t445 = t21 ^ t74;
		const uint32_t t446 = t96 ^ t122;
		const uint32_t t447 = t172 ^ t181;
		const uint32_t t448 = t189 ^ t444;
		const uint32_t t449 = t445 ^ t446;
		const uint32_t t450 = t447 ^ t448;
		const uint32_t t451 = t449 ^ t450;
		const uint32_t t452 = t2 ^ t6;
		const uint32_t t453 = t23 ^ t67;
		const uint32_t t454 = t79 ^ t138;
		const uint32_t t455 = t189 ^ t216;
		const uint32_t t456 = t223 ^ t452;
		const uint32_t t457 = t453 ^ t454;
		const uint32_t t458 = t455 ^ t456;
		const uint32_t t459 = t457 ^ t458;
		const uint32_t t460 = x[0] ^ x[6];
		const uint32_t t461 = t2 ^ t47;
		const uint32_t t462 = t82 ^ t84;
		const uint32_t t463 = t107 ^ t108;
		const uint32_t t464 = t204 ^ t460;
		const uint32_t t465 = t461 ^ t462;
		const uint32_t t466 = t463 ^ t464;
		const uint32_t t467 = t465 ^ t466;
		const uint32_t t468 = x[6] ^ x[59];
		const uint32_t t469 = t22 ^ t45;
		const uint32_t t470 = t50 ^ t79;
		const uint32_t t471 = t118 ^ t122;
		const uint32_t t472 = t167 ^ t468;
		const uint32_t t473 = t469 ^ t470;
		const uint32_t t474 = t471 ^ t472;
		const uint32_t t475 = t473 ^ t474;
		const uint32_t t476 = x[0] ^ t19;
		const uint32_t t477 = t25 ^ t54;
		const uint32_t t478 = t58 ^ t96;
		const uint32_t t479 = t220 ^ t222;
		const uint32_t t480 = t233 ^ t476;
		const uint32_t t481 = t477 ^ t478;
		const uint32_t t482 = t479 ^ t480;
		const uint32_t t483 = t481 ^ t482;
		const uint32_t t484 = x[50] ^ x[62];
		const uint32_t t485 = x[63] ^ t41;
		const uint32_t t486 = t68 ^ t124;
		const uint32_t t487 = t159 ^ t173;
		const uint32_t t488 = t177 ^ t484;
		const uint32_t t489 = t485 ^ t486;
		const uint32_t t490 = t487 ^ t488;
		const uint32_t t491 = t489 ^ t490;
		const uint32_t t492 = x[4] ^ x[29];
		const uint32_t t493 = x[57] ^ t71;
		const uint32_t t494 = t85 ^ t86;
		const uint32_t t495 = t107 ^ t109;
		const uint32_t t496 = t164 ^ t492;
		const uint32_t t497 = t493 ^ t494;
		const uint32_t t498 = t495 ^ t496;
		const uint32_t t499 = t497 ^ t498;
		const uint32_t t500 = x[4] ^ x[5];
		const uint32_t t501 = t24 ^ t57;
		const uint32_t t502 = t62 ^ t119;
		const uint32_t t503 = t160 ^ t161;
		const uint32_t t504 = t190 ^ t500;
		const uint32_t t505 = t501 ^ t502;
		const uint32_t t506 = t503 ^ t504;
		const uint32_t t507 = t505 ^ t506;
		const uint32_t t508 = t19 ^ t38;
		const uint32_t t509 = t39 ^ t43;
		const uint32_t t510 = t112 ^ t120;
		const uint32_t t511 = t121 ^ t141;
		const uint32_t t512 = t178 ^ t207;
		const uint32_t t513 = t508 ^ t509;
		const uint32_t t514 = t510 ^ t511;
		const uint32_t t515 = t512 ^ t513;
		const uint32_t t516 = t514 ^ t515;
		const uint32_t t517 = x[18] ^ x[24];
		const uint32_t t518 = x[60] ^ t10;
		const uint32_t t519 = t13 ^ t40;
		const uint32_t t520 = t109 ^ t130;
		const uint32_t t521 = t170 ^ t235;
		const uint32_t t522 = t517 ^ t518;
		const uint32_t t523 = t519 ^ t520;
		const uint32_t t524 = t521 ^ t522;
		const uint32_t t525 = t523 ^ t524;
		const uint32_t t526 = x[11] ^ x[45];
		const uint32_t t527 = x[63] ^ t49;
		const uint32_t t528 = t53 ^ t97;
		const uint32_t t529 = t143 ^ t185;
		const uint32_t t530 = t242 ^ t243;
		const uint32_t t531 = t526 ^ t527;
		const uint32_t t532 = t528 ^ t529;
		const uint32_t t533 = t530 ^ t531;
		const uint32_t t534 = t532 ^ t533;
		const uint32_t t535 = x[52] ^ t13;
		const uint32_t t536 = t14 ^ t17;
		const uint32_t t537 = t45 ^ t80;
		const uint32_t t538 = t105 ^ t113;
		const uint32_t t539 = t129 ^ t183;
		const uint32_t t540 = t535 ^ t536;
		const uint32_t t541 = t537 ^ t538;
		const uint32_t t542 = t539 ^ t540;
		const uint32_t t543 = t541 ^ t542;
		const uint32_t t544 = x[6] ^ x[13];
		const uint32_t t545 = x[32] ^ t73;
		const uint32_t t546 = t90 ^ t96;
		const uint32_t t547 = t197 ^ t221;
		const uint32_t t548 = t228 ^ t229;
		const uint32_t t549 = t544 ^ t545;
		const uint32_t t550 = t546 ^ t547;
		const uint32_t t551 = t548 ^ t549;
		const uint32_t t552 = t550 ^ t551;
		const uint32_t t553 = x[40] ^ t23;
		const uint32_t t554 = t34 ^ t38;
		const uint32_t t555 = t73 ^ t122;
		const uint32_t t556 = t133 ^ t204;
		const uint32_t t557 = t210 ^ t211;
		const uint32_t t558 = t553 ^ t554;
		const uint32_t t559 = t555 ^ t556;
		const uint32_t t560 = t557 ^ t558;
		const uint32_t t561 = t559 ^ t560;
		const uint32_t t562 = x[24] ^ x[42];
		const uint32_t t563 = x[45] ^ x[49];
		const uint32_t t564 = t22 ^ t69;
		const uint32_t t565 = t199 ^ t200;
		const uint32_t t566 = t240 ^ t241;
		const uint32_t t567 = t562 ^ t563;
		const uint32_t t568 = t564 ^ t565;
		const uint32_t t569 = t566 ^ t567;
		const uint32_t t570 = t568 ^ t569;
		const uint32_t t571 = x[22] ^ x[25];
		const uint32_t t572 = x[44] ^ t15;
		const uint32_t t573 = t59 ^ t79;
		const uint32_t t574 = t130 ^ t140;
		const uint32_t t575 = t228 ^ t232;
		const uint32_t t576 = t571 ^ t572;
		const uint32_t t577 = t573 ^ t574;
		const uint32_t t578 = t575 ^ t576;
		const uint32_t t579 = t577 ^ t578;
		const uint32_t t580 = x[15] ^ t27;
		const uint32_t t581 = t111 ^ t115;
		const uint32_t t582 = t131 ^ t133;
		const uint32_t t583 = t135 ^ t137;
		const uint32_t t584 = t184 ^ t217;
		const uint32_t t585 = t580 ^ t581;
		const uint32_t t586 = t582 ^ t583;
		const uint32_t t587 = t584 ^ t585;
		const uint32_t t588 = t586 ^ t587;
		const uint32_t t589 = x[3] ^ x[9];
		const uint32_t t590 = t4 ^ t56;
		const uint32_t t591 = t85 ^ t88;
		const uint32_t t592 = t119 ^ t125;
		const uint32_t t593 = t175 ^ t196;
		const uint32_t t594 = t589 ^ t590;
		const uint32_t t595 = t591 ^ t592;
		const uint32_t t596 = t593 ^ t594;
		const uint32_t t597 = t595 ^ t596;
		const uint32_t t598 = x[6] ^ x[14];
		const uint32_t t599 = x[24] ^ t33;
		const uint32_t t600 = t34 ^ t75;
		const uint32_t t601 = t77 ^ t105;
		const uint32_t t602 = t190 ^ t219;
		const uint32_t t603 = t598 ^ t599;
		const uint32_t t604 = t600 ^ t601;
		const uint32_t t605 = t602 ^ t603;
		const uint32_t t606 = t604 ^ t605;
		const uint32_t t607 = x[9] ^ x[11];
		const uint32_t t608 = x[21] ^ x[27];
		const uint32_t t609 = t21 ^ t23;
		const uint32_t t610 = t118 ^ t227;
		const uint32_t t611 = t231 ^ t232;
		const uint32_t t612 = t607 ^ t608;
		const uint32_t t613 = t609 ^ t610;
		const uint32_t t614 = t611 ^ t612;
		const uint32_t t615 = t613 ^ t614;
		const uint32_t t616 = x[19] ^ x[33];
		const uint32_t t617 = x[49] ^ t17;
		const uint32_t t618 = t44 ^ t64;
		const uint32_t t619 = t86 ^ t139;
		const uint32_t t620 = t203 ^ t213;
		const uint32_t t621 = t236 ^ t616;
		const uint32_t t622 = t617 ^ t618;
		const uint32_t t623 = t619 ^ t620;
		const uint32_t t624 = t621 ^ t622;
		const uint32_t t625 = t623 ^ t624;
		const uint32_t t626 = x[0] ^ x[20];
		const uint32_t t627 = t32 ^ t91;
		const uint32_t t628 = t93 ^ t237;
		const uint32_t t629 = t238 ^ t239;
		const uint32_t t630 = t240 ^ t242;
		const uint32_t t631 = t244 ^ t626;
		const uint32_t t632 = t627 ^ t628;
		const uint32_t t633 = t629 ^ t630;
		const uint32_t t634 = t631 ^ t632;
		const uint32_t t635 = t633 ^ t634;
		const uint32_t t636 = x[35] ^ x[43];
		const uint32_t t637 = x[50] ^ t5;
		const uint32_t t638 = t48 ^ t65;
		const uint32_t t639 = t97 ^ t121;
		const uint32_t t640 = t131 ^ t158;
		const uint32_t t641 = t210 ^ t636;
		const uint32_t t642 = t637 ^ t638;
		const uint32_t t643 = t639 ^ t640;
		const uint32_t t644 = t641 ^ t642;
		const uint32_t t645 = t643 ^ t644;
		const uint32_t t646 = x[29] ^ x[54];
		const uint32_t t647 = x[58] ^ x[63];
		const uint32_t t648 = t9 ^ t36;
		const uint32_t t649 = t59 ^ t77;
		const uint32_t t650 = t123 ^ t217;
		const uint32_t t651 = t222 ^ t646;
		const uint32_t t652 = t647 ^ t648;
		const uint32_t t653 = t649 ^ t650;
		const uint32_t t654 = t651 ^ t652;
		const uint32_t t655 = t653 ^ t654;
		const uint32_t t656 = x[50] ^ x[52];
		const uint32_t t657 = x[58] ^ t18;
		const uint32_t t658 = t51 ^ t52;
		const uint32_t t659 = t136 ^ t205;
		const uint32_t t660 = t208 ^ t233;
		const uint32_t t661 = t235 ^ t656;
		const uint32_t t662 = t657 ^ t658;
		const uint32_t t663 = t659 ^ t660;
		const uint32_t t664 = t661 ^ t662;
		const uint32_t t665 = t663 ^ t664;
		const uint32_t t666 = x[4] ^ x[10];
		const uint32_t t667 = x[55] ^ x[59];
		const uint32_t t668 = t37 ^ t43;
		const uint32_t t669 = t72 ^ t113;
		const uint32_t t670 = t135 ^ t198;
		const uint32_t t671 = t201 ^ t211;
		const uint32_t t672 = t666 ^ t667;
		const uint32_t t673 = t668 ^ t669;
		const uint32_t t674 = t670 ^ t671;
		const uint32_t t675 = t672 ^ t673;
		const uint32_t t676 = t674 ^ t675;
		const uint32_t t677 = x[15] ^ x[39];
		const uint32_t t678 = x[40] ^ t11;
		const uint32_t t679 = t17 ^ t24;
		const uint32_t t680 = t28 ^ t71;
		const uint32_t t681 = t74 ^ t88;
		const uint32_t t682 = t141 ^ t215;
		const uint32_t t683 = t677 ^ t678;
		const uint32_t t684 = t679 ^ t680;
		const uint32_t t685 = t681 ^ t682;
		const uint32_t t686 = t683 ^ t684;
		const uint32_t t687 = t685 ^ t686;
		const uint32_t t688 = x[1] ^ x[48];
		const uint32_t t689 = x[56] ^ t38;
		const uint32_t t690 = t44 ^ t75;
		const uint32_t t691 = t76 ^ t94;
		const uint32_t t692 = t96 ^ t124;
		const uint32_t t693 = t241 ^ t243;
		const uint32_t t694 = t688 ^ t689;
		const uint32_t t695 = t690 ^ t691;
		const uint32_t t696 = t692 ^ t693;
		const uint32_t t697 = t694 ^ t695;
		const uint32_t t698 = t696 ^ t697;
		const uint32_t t699 = x[3] ^ x[13];
		const uint32_t t700 = x[17] ^ x[38];
		const uint32_t t701 = x[43] ^ t28;
		const uint32_t t702 = t39 ^ t84;
		const uint32_t t703 = t142 ^ t209;
		const uint32_t t704 = t223 ^ t236;
		const uint32_t t705 = t699 ^ t700;
		const uint32_t t706 = t701 ^ t702;
		const uint32_t t707 = t703 ^ t704;
		const uint32_t t708 = t705 ^ t706;
		const uint32_t t709 = t707 ^ t708;
		const uint32_t t710 = x[13] ^ x[23];
		const uint32_t t711 = x[29] ^ x[52];
		const uint32_t t712 = t8 ^ t16;
		const uint32_t t713 = t25 ^ t35;
		const uint32_t t714 = t92 ^ t95;
		const uint32_t t715 = t141 ^ t225;
		const uint32_t t716 = t244 ^ t710;
		const uint32_t t717 = t711 ^ t712;
		const uint32_t t718 = t713 ^ t714;
		const uint32_t t719 = t715 ^ t716;
		const uint32_t t720 = t717 ^ t718;
		const uint32_t t721 = t719 ^ t720;
		const uint32_t t722 = x[12] ^ x[13];
		const uint32_t t723 = x[15] ^ x[30];
		const uint32_t t724 = x[42] ^ x[55];
		const uint32_t t725 = t29 ^ t34;
		const uint32_t t726 = t42 ^ t245;
		const uint32_t t727 = t247 ^ t249;
		const uint32_t t728 = t250 ^ t722;
		const uint32_t t729 = t723 ^ t724;
		const uint32_t t730 = t725 ^ t726;
		const uint32_t t731 = t727 ^ t728;
		const uint32_t t732 = t729 ^ t730;
		const uint32_t t733 = t731 ^ t732;
		y[0] = t266;
		y[1] = t271;
		y[2] = t380;
		y[3] = t516;
		y[4] = t387;
		y[5] = t394;
		y[6] = t307;
		y[7] = t313;
		y[8] = t625;
		y[9] = t319;
		y[10] = t676;
		y[11] = t276;
		y[12] = t401;
		y[13] = t281;
		y[14] = t286;
		y[15] = t525;
		y[16] = t408;
		y[17] = t687;
		y[18] = t635;
		y[19] = t721;
		y[20] = t451;
		y[21] = t645;
		y[22] = t291;
		y[23] = t534;
		y[24] = t325;
		y[25] = t655;
		y[26] = t543;
		y[27] = t459;
		y[28] = t698;
		y[29] = t665;
		y[30] = t415;
		y[31] = t331;
		y[32] = t337;
		y[33] = t467;
		y[34] = t552;
		y[35] = t561;
		y[36] = t475;
		y[37] = t257;
		y[38] = t483;
		y[39] = t343;
		y[40] = t253;
		y[41] = t349;
		y[42] = t355;
		y[43] = t570;
		y[44] = t491;
		y[45] = t422;
		y[46] = t261;
		y[47] = t296;
		y[48] = t429;
		y[49] = t436;
		y[50] = t579;
		y[51] = t588;
		y[52] = t733;
		y[53] = t709;
		y[54] = t301;
		y[55] = t499;
		y[56] = t361;
		y[57] = t367;
		y[58] = t597;
		y[59] = t507;
		y[60] = t606;
		y[61] = t443;
		y[62] = t615;
		y[63] = t373;
	}

	static inline void ct_l_single_bs(uint64_t s[8])
	{
		uint32_t x[64], y[64];
		for (int b = 0; b < 8; ++b)
		{
			const uint64_t sb = s[b];
			x[b +  0] = static_cast<uint32_t>(sb & 0xffu);
			x[b +  8] = static_cast<uint32_t>((sb >>  8) & 0xffu);
			x[b + 16] = static_cast<uint32_t>((sb >> 16) & 0xffu);
			x[b + 24] = static_cast<uint32_t>((sb >> 24) & 0xffu);
			x[b + 32] = static_cast<uint32_t>((sb >> 32) & 0xffu);
			x[b + 40] = static_cast<uint32_t>((sb >> 40) & 0xffu);
			x[b + 48] = static_cast<uint32_t>((sb >> 48) & 0xffu);
			x[b + 56] = static_cast<uint32_t>((sb >> 56) & 0xffu);
		}
		ct_l_slp(x, y);
		for (int b = 0; b < 8; ++b)
		{
			s[b] =  static_cast<uint64_t>(y[b +  0] & 0xffu)
			     | (static_cast<uint64_t>(y[b +  8] & 0xffu) <<  8)
			     | (static_cast<uint64_t>(y[b + 16] & 0xffu) << 16)
			     | (static_cast<uint64_t>(y[b + 24] & 0xffu) << 24)
			     | (static_cast<uint64_t>(y[b + 32] & 0xffu) << 32)
			     | (static_cast<uint64_t>(y[b + 40] & 0xffu) << 40)
			     | (static_cast<uint64_t>(y[b + 48] & 0xffu) << 48)
			     | (static_cast<uint64_t>(y[b + 56] & 0xffu) << 56);
		}
	}

	static inline void ct_l_pair_bs(uint64_t K[8], uint64_t T[8])
	{
		uint32_t x[64], y[64];
		for (int b = 0; b < 8; ++b)
		{
			const uint64_t kb = K[b];
			const uint64_t tb = T[b];
			x[b +  0] = static_cast<uint32_t>((kb & 0xffu) | ((tb & 0xffu) << 8));
			x[b +  8] = static_cast<uint32_t>(((kb >>  8) & 0xffu) | (tb & 0xff00u));
			x[b + 16] = static_cast<uint32_t>(((kb >> 16) & 0xffu) | ((tb >>  8) & 0xff00u));
			x[b + 24] = static_cast<uint32_t>(((kb >> 24) & 0xffu) | ((tb >> 16) & 0xff00u));
			x[b + 32] = static_cast<uint32_t>(((kb >> 32) & 0xffu) | ((tb >> 24) & 0xff00u));
			x[b + 40] = static_cast<uint32_t>(((kb >> 40) & 0xffu) | ((tb >> 32) & 0xff00u));
			x[b + 48] = static_cast<uint32_t>(((kb >> 48) & 0xffu) | ((tb >> 40) & 0xff00u));
			x[b + 56] = static_cast<uint32_t>(((kb >> 56) & 0xffu) | ((tb >> 48) & 0xff00u));
		}
		ct_l_slp(x, y);
		for (int b = 0; b < 8; ++b)
		{
			K[b] =  static_cast<uint64_t>(y[b +  0] & 0xffu)
			     | (static_cast<uint64_t>(y[b +  8] & 0xffu) <<  8)
			     | (static_cast<uint64_t>(y[b + 16] & 0xffu) << 16)
			     | (static_cast<uint64_t>(y[b + 24] & 0xffu) << 24)
			     | (static_cast<uint64_t>(y[b + 32] & 0xffu) << 32)
			     | (static_cast<uint64_t>(y[b + 40] & 0xffu) << 40)
			     | (static_cast<uint64_t>(y[b + 48] & 0xffu) << 48)
			     | (static_cast<uint64_t>(y[b + 56] & 0xffu) << 56);
			T[b] =  static_cast<uint64_t>((y[b +  0] >> 8) & 0xffu)
			     | (static_cast<uint64_t>((y[b +  8] >> 8) & 0xffu) <<  8)
			     | (static_cast<uint64_t>((y[b + 16] >> 8) & 0xffu) << 16)
			     | (static_cast<uint64_t>((y[b + 24] >> 8) & 0xffu) << 24)
			     | (static_cast<uint64_t>((y[b + 32] >> 8) & 0xffu) << 32)
			     | (static_cast<uint64_t>((y[b + 40] >> 8) & 0xffu) << 40)
			     | (static_cast<uint64_t>((y[b + 48] >> 8) & 0xffu) << 48)
			     | (static_cast<uint64_t>((y[b + 56] >> 8) & 0xffu) << 56);
		}
	}

	static inline void xor_blocks(uint64_t* block, const uint64_t* toxor)
	{
		block[0] ^= toxor[0];
		block[1] ^= toxor[1];
		block[2] ^= toxor[2];
		block[3] ^= toxor[3];
		block[4] ^= toxor[4];
		block[5] ^= toxor[5];
		block[6] ^= toxor[6];
		block[7] ^= toxor[7];
	}

	static inline void gN(uint64_t* h, const unsigned char* m, uint64_t N)
	{
		uint64_t K[8];
		uint64_t tmp[8];
		uint64_t m_bs[8];
		memcpy(K, h, 64);
		load_le_block(m_bs, m, 8);
		K[0] ^= N;
		to_bitplanes_64(K);
		streebog_pi_bs(K);
		ct_p_bs(K);
		ct_l_single_bs(K);
		memcpy(tmp, K, 64);
		to_bitplanes_64(m_bs);
		xor_blocks(K, m_bs);
		for (int i = 0; i < 12; i++)
		{
			streebog_pi_bs(K);
			ct_p_bs(K);
			xor_blocks(tmp, &streebog_constants<void>::RC_BS[i][0]);
			streebog_pi_bs(tmp);
			ct_p_bs(tmp);
			ct_l_pair_bs(K, tmp);
			xor_blocks(K, tmp);
		}
		xor_blocks(K, m_bs);
		from_bitplanes_64(K);
		xor_blocks(h, K);
	}

	static inline void addm(const unsigned char* m, uint64_t* h)
	{
		uint64_t m64[8];
		load_le_block(m64, m, 8);
		uint64_t carry = 0;
		for (int i = 0; i < 8; i++)
		{
			const uint64_t a = h[i];
			const uint64_t b = m64[i];
			const uint64_t t = a + b;
			const uint64_t c1 = ((a & b) | ((a | b) & ~t)) >> 63;
			const uint64_t sum = t + carry;
			const uint64_t c2 = ((t & carry) | ((t | carry) & ~sum)) >> 63;
			carry = c1 | c2;
			h[i] = sum;
		}
	}

#else

	template<int I>
	static inline uint64_t lps(unsigned char* ch)
	{
		return streebog_constants<void>::T[0][(ch[I])]
			^ streebog_constants<void>::T[1][(ch[8 + I])]
			^ streebog_constants<void>::T[2][(ch[16 + I])]
			^ streebog_constants<void>::T[3][(ch[24 + I])]
			^ streebog_constants<void>::T[4][(ch[32 + I])]
			^ streebog_constants<void>::T[5][(ch[40 + I])]
			^ streebog_constants<void>::T[6][(ch[48 + I])]
			^ streebog_constants<void>::T[7][(ch[56 + I])];
	}

	static inline void lps_block(uint64_t* block)
	{
		unsigned char ch[64];
		store_le_bytes(ch, block, 0, 64);

		block[0] = lps<0>(ch);
		block[1] = lps<1>(ch);
		block[2] = lps<2>(ch);
		block[3] = lps<3>(ch);
		block[4] = lps<4>(ch);
		block[5] = lps<5>(ch);
		block[6] = lps<6>(ch);
		block[7] = lps<7>(ch);
	}

	static inline void xor_blocks(uint64_t* block, const uint64_t* toxor)
	{
		block[0] ^= toxor[0];
		block[1] ^= toxor[1];
		block[2] ^= toxor[2];
		block[3] ^= toxor[3];
		block[4] ^= toxor[4];
		block[5] ^= toxor[5];
		block[6] ^= toxor[6];
		block[7] ^= toxor[7];
	}

	static inline void e(uint64_t* K, const unsigned char* m)
	{
		uint64_t tmp[8];
		uint64_t m64[8];
		memcpy(tmp, K, 64);
		load_le_block(m64, m, 8);
		xor_blocks(K, m64);
		for (int i = 0; i < 12; i++)
		{
			lps_block(K);
			xor_blocks(tmp, &streebog_constants<void>::RC[i][0]);
			lps_block(tmp);
			xor_blocks(K, tmp);
		}
	}

	static inline void gN(uint64_t* h, const unsigned char* m, uint64_t N)
	{
		uint64_t hN[8];
		uint64_t m64[8];
		memcpy(hN, h, 64);
		load_le_block(m64, m, 8);
		hN[0] ^= N;
		lps_block(hN);
		e(hN, m);
		xor_blocks(h, hN);
		xor_blocks(h, m64);
	}

	static inline void addm(const unsigned char* m, uint64_t* h)
	{
		uint64_t m64[8];
		load_le_block(m64, m, 8);
		uint64_t carry = 0;
		for (int i = 0; i < 8; i++)
		{
			uint64_t t = h[i] + m64[i];
			bool overflow = t < h[i];
			uint64_t sum = t + carry;
			carry = (overflow || sum < t) ? 1 : 0;
			h[i] = sum;
		}
	}

#endif

}

template<size_t HS = 0>
class streebog_provider
{
public:
	static const bool is_xof = false;

	template<size_t hss=HS, typename std::enable_if<hss == 0>::type* = nullptr>
	streebog_provider(size_t hashsize)
		: hs(hashsize)
	{
		validate_hash_size(hashsize, { 256, 512 });
	}

	template<size_t hss=HS, typename std::enable_if<hss != 0>::type* = nullptr>
	streebog_provider()
		: hs(hss)
	{
		static_assert(hss == 256 || hss == 512, "invalid hash size");
	}

	~streebog_provider()
	{
		clear();
	}

	inline void init()
	{
		pos = 0;
		total = 0;
		memset(&h[0], hs == 512 ? 0 : 1, sizeof(uint64_t) * 8);
		memset(&S[0], 0, sizeof(uint64_t) * 8);
	}

	inline void update(const unsigned char* data, size_t len)
	{
		detail::absorb_bytes(data, len, 64, 64, m.data(), pos, total,
			[this](const unsigned char* data, size_t len) { transform(data, len, false); });
	}

	inline void final(unsigned char* hash)
	{
		m[pos++] = 0x01;
		if (pos != 64)
			memset(&m[pos], 0, 64 - pos);
		transform(&m[0], 1, false);
		total += (pos - 1) * 8;

		store_le<uint64_t>(&m[0], total);
		memset(&m[sizeof(total)], 0, 64 - sizeof(total));
		transform(&m[0], 1, true);
#if DIGESTPP_BIG_ENDIAN
		store_le_bytes(m.data(), S.data(), 0, 64);
		transform(m.data(), 1, true);
#else
		transform(reinterpret_cast<const unsigned char*>(&S[0]), 1, true);
#endif

		store_le_bytes(hash, h.data(), 64 - hash_size() / 8, hash_size() / 8);
	}

	inline void clear()
	{
		zero_memory(h);
		zero_memory(S);
		zero_memory(m);
	}

	inline size_t hash_size() const { return hs; }

private:
	inline void transform(const unsigned char* mp, size_t num_blks, bool final)
	{
		for (size_t blk = 0; blk < num_blks; blk++)
		{
			streebog_functions::gN(&h[0], mp + blk * 64, final ? 0ULL : total + static_cast<uint64_t>(blk) * 512);

			if (!final)
				streebog_functions::addm(mp + blk * 64, &S[0]);
		}
	}

	std::array<uint64_t, 8> h;
	std::array<uint64_t, 8> S;
	std::array<unsigned char, 64> m;
	size_t hs;
	size_t pos;
	uint64_t total;

};

} // namespace detail

} // namespace digestpp

#endif
