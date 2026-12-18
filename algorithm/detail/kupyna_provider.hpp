/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_KUPYNA_HPP
#define DIGESTPP_PROVIDERS_KUPYNA_HPP

#include "../../detail/functions.hpp"
#include "../../detail/absorb_data.hpp"
#include "../../detail/validate_hash_size.hpp"
#include "constants/kupyna_constants.hpp"
#if defined(DIGESTPP_CONSTANT_TIME) && DIGESTPP_CONSTANT_TIME
#include "../../detail/ct_primitives.hpp"
#endif
#include <array>
#include <type_traits>

namespace digestpp
{

namespace detail
{

namespace kupyna_functions
{
#if defined(DIGESTPP_CONSTANT_TIME) && DIGESTPP_CONSTANT_TIME
	// Clean-room bitsliced Kupyna SBox0 (363 GE (228 DAG + 15 decoder + 120 mux), {4,5,7} | Seed: 11595545)
	static inline void ct_kupyna_sbox0(uint64_t s[8])
	{
		const uint64_t x0 = s[0], x1 = s[1], x2 = s[2], x3 = s[3],
		               x4 = s[4], x5 = s[5], x6 = s[6], x7 = s[7];

		// 3-to-8 decoder (15 GE Universal)
		const uint64_t i0 = ~x4, i1 = ~x5, i2 = ~x7;
		const uint64_t n00 = i1 & i0, n01 = i1 & x4, n10 = x5 & i0, n11 = x5 & x4;
		const uint64_t d0 = i2 & n00, d1 = i2 & n01, d2 = i2 & n10, d3 = i2 & n11;
		const uint64_t d4 = x7 & n00, d5 = x7 & n01, d6 = x7 & n10, d7 = x7 & n11;

		uint64_t o0 = 0, o1 = 0, o2 = 0, o3 = 0, o4 = 0, o5 = 0, o6 = 0, o7 = 0;

		// 5->1 cofactor DAG (228 GE) with interleaved mux (120 GE)
		const uint64_t t0 = ~x0;
		const uint64_t t1 = x0 ^ x1;
		const uint64_t t2 = x3 | x6;
		const uint64_t t3 = x2 & t2;
		const uint64_t t4 = x6 & t1;
		const uint64_t t5 = t3 | t4;
		const uint64_t t6 = x0 ^ x3;
		const uint64_t t7 = ~x1;
		const uint64_t t8 = t6 | t7;
		const uint64_t t9 = t5 ^ t8;
		o2 = (t9 & d2);
		const uint64_t t10 = x6 ^ t8;
		const uint64_t t11 = x0 | t10;
		const uint64_t t12 = x2 ^ x3;
		const uint64_t t13 = t11 & t12;
		const uint64_t t14 = x2 ^ t7;
		const uint64_t t15 = t13 ^ t14;
		o7 = (t15 & d5);
		const uint64_t t16 = t6 & t11;
		const uint64_t t17 = x1 ^ t16;
		const uint64_t t18 = x1 ^ t13;
		const uint64_t t19 = t17 | t18;
		const uint64_t t20 = t19 ^ t5;
		o3 = (t20 & d7);
		const uint64_t t21 = t2 & t18;
		const uint64_t t22 = t10 | t13;
		const uint64_t t23 = t21 ^ t22;
		const uint64_t t24 = x0 ^ x2;
		const uint64_t t25 = x3 & t24;
		const uint64_t t26 = t23 ^ t25;
		o5 = (t26 & d7);
		const uint64_t t27 = t6 | t26;
		const uint64_t t28 = t21 | t24;
		const uint64_t t29 = t27 ^ t28;
		const uint64_t t30 = t17 | t26;
		const uint64_t t31 = t29 ^ t30;
		o2 |= (t31 & d7);
		const uint64_t t32 = t28 | t31;
		const uint64_t t33 = t32 ^ t9;
		o2 |= (t33 & d1);
		const uint64_t t34 = t1 | t14;
		const uint64_t t35 = t26 & t34;
		const uint64_t t36 = t7 & t15;
		const uint64_t t37 = t33 ^ t36;
		const uint64_t t38 = t35 ^ t37;
		o4 = (t38 & d4);
		const uint64_t t39 = x6 ^ t38;
		const uint64_t t40 = t39 & t15;
		const uint64_t t41 = t23 | t29;
		const uint64_t t42 = t40 ^ t41;
		o1 = (t42 & d1);
		const uint64_t t43 = t27 ^ t40;
		const uint64_t t44 = t43 & t22;
		const uint64_t t45 = t5 | t35;
		const uint64_t t46 = t44 ^ t45;
		o6 = (t46 & d6);
		const uint64_t t47 = t1 | t22;
		const uint64_t t48 = t47 & t45;
		const uint64_t t49 = t2 ^ t37;
		const uint64_t t50 = t48 ^ t49;
		o0 = (t50 & d5);
		const uint64_t t51 = t20 & t42;
		const uint64_t t52 = t51 | t49;
		const uint64_t t53 = t19 ^ t38;
		const uint64_t t54 = t52 ^ t53;
		o3 |= (t54 & d0);
		const uint64_t t55 = t14 & t22;
		const uint64_t t56 = t55 & t53;
		const uint64_t t57 = t3 ^ t37;
		const uint64_t t58 = t56 ^ t57;
		o7 |= (t58 & d3);
		const uint64_t t59 = t13 ^ t27;
		const uint64_t t60 = t59 ^ t58;
		const uint64_t t61 = t51 ^ t54;
		const uint64_t t62 = t60 ^ t61;
		o0 |= (t62 & d4);
		const uint64_t t63 = t27 & t41;
		const uint64_t t64 = t63 ^ t58;
		const uint64_t t65 = t1 & t12;
		const uint64_t t66 = t64 ^ t65;
		o0 |= (t66 & d2);
		const uint64_t t67 = t54 & t57;
		const uint64_t t68 = t67 ^ t0;
		const uint64_t t69 = t20 & t46;
		const uint64_t t70 = t68 ^ t69;
		o5 |= (t70 & d6);
		const uint64_t t71 = t46 | t64;
		const uint64_t t72 = t71 & t9;
		const uint64_t t73 = t52 ^ t56;
		const uint64_t t74 = t72 ^ t73;
		o6 |= (t74 & d0);
		const uint64_t t75 = x1 & t73;
		const uint64_t t76 = t6 ^ t68;
		const uint64_t t77 = t75 ^ t76;
		o1 |= (t77 & d3);
		const uint64_t t78 = x1 | t62;
		const uint64_t t79 = t78 ^ t77;
		const uint64_t t80 = t10 ^ t28;
		const uint64_t t81 = t79 ^ t80;
		o3 |= (t81 & d2);
		const uint64_t t82 = t14 & t68;
		const uint64_t t83 = t67 | t79;
		const uint64_t t84 = t82 ^ t83;
		o7 |= (t84 & d7);
		const uint64_t t85 = t4 ^ t84;
		const uint64_t t86 = t85 & t47;
		const uint64_t t87 = t86 ^ t66;
		o5 |= (t87 & d0);
		const uint64_t t88 = t68 & t85;
		const uint64_t t89 = t26 ^ t57;
		const uint64_t t90 = t88 ^ t89;
		o2 |= (t90 & d0);
		const uint64_t t91 = x2 ^ t86;
		const uint64_t t92 = t91 | t82;
		const uint64_t t93 = x1 ^ t11;
		const uint64_t t94 = t92 ^ t93;
		o4 |= (t94 & d5);
		const uint64_t t95 = t82 ^ t88;
		const uint64_t t96 = t59 & t92;
		const uint64_t t97 = t95 ^ t96;
		o4 |= (t97 & d7);
		const uint64_t t98 = t43 & t68;
		const uint64_t t99 = t40 ^ t96;
		const uint64_t t100 = t98 ^ t99;
		o6 |= (t100 & d3);
		const uint64_t t101 = t78 ^ t100;
		const uint64_t t102 = t101 | t72;
		const uint64_t t103 = t102 ^ t32;
		o3 |= (t103 & d6);
		const uint64_t t104 = t34 ^ t103;
		const uint64_t t105 = t104 | t3;
		const uint64_t t106 = t105 ^ t90;
		o5 |= (t106 & d3);
		const uint64_t t107 = t83 ^ t105;
		const uint64_t t108 = t107 | t81;
		const uint64_t t109 = t41 | t100;
		const uint64_t t110 = t108 ^ t109;
		o1 |= (t110 & d6);
		const uint64_t t111 = t42 | t100;
		const uint64_t t112 = t4 ^ t108;
		const uint64_t t113 = t111 ^ t112;
		o7 |= (t113 & d0);
		const uint64_t t114 = t45 & t91;
		const uint64_t t115 = t67 ^ t110;
		const uint64_t t116 = t114 ^ t115;
		o1 |= (t116 & d7);
		const uint64_t t117 = t49 & t87;
		const uint64_t t118 = t28 & t109;
		const uint64_t t119 = t117 ^ t118;
		o6 |= (t119 & d2);
		const uint64_t t120 = t40 ^ t71;
		const uint64_t t121 = t120 | t114;
		const uint64_t t122 = t121 ^ t82;
		o1 |= (t122 & d0);
		const uint64_t t123 = t19 ^ t46;
		const uint64_t t124 = t123 | t65;
		const uint64_t t125 = t16 & t87;
		const uint64_t t126 = t124 ^ t125;
		o4 |= (t126 & d3);
		const uint64_t t127 = t72 ^ t92;
		const uint64_t t128 = t127 & t124;
		const uint64_t t129 = t128 ^ t4;
		o6 |= (t129 & d7);
		const uint64_t t130 = t10 ^ t89;
		const uint64_t t131 = t111 & t123;
		const uint64_t t132 = t130 ^ t131;
		o2 |= (t132 & d3);
		const uint64_t t133 = t20 ^ t85;
		const uint64_t t134 = t121 ^ t125;
		const uint64_t t135 = t133 ^ t134;
		o6 |= (t135 & d4);
		const uint64_t t136 = t49 & t129;
		const uint64_t t137 = t22 | t79;
		const uint64_t t138 = t136 ^ t137;
		o0 |= (t138 & d1);
		const uint64_t t139 = t104 & t137;
		const uint64_t t140 = t139 ^ t34;
		const uint64_t t141 = t67 & t80;
		const uint64_t t142 = t140 ^ t141;
		o1 |= (t142 & d4);
		const uint64_t t143 = t36 | t140;
		const uint64_t t144 = t143 ^ t21;
		o3 |= (t144 & d4);
		const uint64_t t145 = t25 | t95;
		const uint64_t t146 = t145 ^ t130;
		const uint64_t t147 = t39 & t69;
		const uint64_t t148 = t146 ^ t147;
		o7 |= (t148 & d2);
		const uint64_t t149 = t61 & t146;
		const uint64_t t150 = t149 ^ t102;
		o1 |= (t150 & d5);
		const uint64_t t151 = t59 | t64;
		const uint64_t t152 = t151 ^ t40;
		const uint64_t t153 = t65 ^ t148;
		const uint64_t t154 = t152 ^ t153;
		o2 |= (t154 & d6);
		const uint64_t t155 = x0 ^ t2;
		const uint64_t t156 = t116 | t153;
		const uint64_t t157 = t155 ^ t156;
		o3 |= (t157 & d1);
		const uint64_t t158 = t17 & t151;
		const uint64_t t159 = t14 ^ t130;
		const uint64_t t160 = t158 ^ t159;
		o4 |= (t160 & d2);
		const uint64_t t161 = t41 & t155;
		const uint64_t t162 = t132 ^ t147;
		const uint64_t t163 = t161 ^ t162;
		o0 |= (t163 & d6);
		const uint64_t t164 = t102 & t158;
		const uint64_t t165 = t80 & t129;
		const uint64_t t166 = t164 ^ t165;
		o4 |= (t166 & d1);
		const uint64_t t167 = t51 | t107;
		const uint64_t t168 = t55 | t152;
		const uint64_t t169 = t167 ^ t168;
		o6 |= (t169 & d5);
		const uint64_t t170 = t148 | t155;
		const uint64_t t171 = t14 | t35;
		const uint64_t t172 = t170 ^ t171;
		o3 |= (t172 & d5);
		const uint64_t t173 = t5 | t101;
		const uint64_t t174 = t173 & t83;
		const uint64_t t175 = t174 ^ t170;
		o7 |= (t175 & d6);
		const uint64_t t176 = t7 ^ t151;
		const uint64_t t177 = t176 | t76;
		const uint64_t t178 = t133 | t175;
		const uint64_t t179 = t177 ^ t178;
		o0 |= (t179 & d0);
		const uint64_t t180 = t68 ^ t71;
		const uint64_t t181 = t96 ^ t177;
		const uint64_t t182 = t180 ^ t181;
		o7 |= (t182 & d1);
		const uint64_t t183 = t26 ^ t177;
		const uint64_t t184 = t124 | t175;
		const uint64_t t185 = t183 ^ t184;
		o6 |= (t185 & d1);
		const uint64_t t186 = t52 & t184;
		const uint64_t t187 = t186 | t141;
		const uint64_t t188 = t187 ^ t172;
		o5 |= (t188 & d1);
		const uint64_t t189 = t139 | t186;
		const uint64_t t190 = t189 & t126;
		const uint64_t t191 = t190 ^ t63;
		o1 |= (t191 & d2);
		const uint64_t t192 = t18 ^ t51;
		const uint64_t t193 = t156 | t186;
		const uint64_t t194 = t192 ^ t193;
		o0 |= (t194 & d7);
		const uint64_t t195 = t54 ^ t155;
		const uint64_t t196 = t195 & t179;
		const uint64_t t197 = t111 & t127;
		const uint64_t t198 = t196 ^ t197;
		o2 |= (t198 & d4);
		const uint64_t t199 = t94 ^ t196;
		const uint64_t t200 = t98 ^ t188;
		const uint64_t t201 = t199 ^ t200;
		o5 |= (t201 & d5);
		const uint64_t t202 = t75 | t199;
		const uint64_t t203 = t111 ^ t124;
		const uint64_t t204 = t202 ^ t203;
		o4 |= (t204 & d6);
		const uint64_t t205 = t87 ^ t198;
		const uint64_t t206 = t56 | t204;
		const uint64_t t207 = t205 ^ t206;
		o4 |= (t207 & d0);
		const uint64_t t208 = t137 & t195;
		const uint64_t t209 = t157 ^ t171;
		const uint64_t t210 = t208 ^ t209;
		o7 |= (t210 & d4);
		const uint64_t t211 = t58 ^ t204;
		const uint64_t t212 = t211 & t26;
		const uint64_t t213 = t212 ^ x0;
		o0 |= (t213 & d3);
		const uint64_t t214 = t54 & t178;
		const uint64_t t215 = t214 | t129;
		const uint64_t t216 = t127 ^ t181;
		const uint64_t t217 = t215 ^ t216;
		o5 |= (t217 & d2);
		const uint64_t t218 = t80 ^ t189;
		const uint64_t t219 = t49 ^ t215;
		const uint64_t t220 = t218 ^ t219;
		o5 |= (t220 & d4);
		const uint64_t t221 = x3 & t168;
		const uint64_t t222 = t221 ^ t134;
		const uint64_t t223 = t112 ^ t192;
		const uint64_t t224 = t222 ^ t223;
		o2 |= (t224 & d5);
		const uint64_t t225 = t162 | t222;
		const uint64_t t226 = t118 | t160;
		const uint64_t t227 = t225 ^ t226;
		o3 |= (t227 & d3);

		s[0] = o0;
		s[1] = o1;
		s[2] = o2;
		s[3] = o3;
		s[4] = o4;
		s[5] = o5;
		s[6] = o6;
		s[7] = o7;
	}

	// Clean-room bitsliced Kupyna SBox1 (364 GE (229 DAG + 15 decoder + 120 mux), {0,1,4} | Seed: 69127566)
	static inline void ct_kupyna_sbox1(uint64_t s[8])
	{
		const uint64_t x0 = s[0], x1 = s[1], x2 = s[2], x3 = s[3],
		               x4 = s[4], x5 = s[5], x6 = s[6], x7 = s[7];

		// 3-to-8 decoder (15 GE Universal)
		const uint64_t i0 = ~x0, i1 = ~x1, i2 = ~x4;
		const uint64_t n00 = i1 & i0, n01 = i1 & x0, n10 = x1 & i0, n11 = x1 & x0;
		const uint64_t d0 = i2 & n00, d1 = i2 & n01, d2 = i2 & n10, d3 = i2 & n11;
		const uint64_t d4 = x4 & n00, d5 = x4 & n01, d6 = x4 & n10, d7 = x4 & n11;

		uint64_t o0 = 0, o1 = 0, o2 = 0, o3 = 0, o4 = 0, o5 = 0, o6 = 0, o7 = 0;

		// 5->1 cofactor DAG (229 GE) with interleaved mux (120 GE)
		const uint64_t t0 = ~x2;
		const uint64_t t1 = x3 & x7;
		const uint64_t t2 = ~x5;
		const uint64_t t3 = t1 | t2;
		const uint64_t t4 = x6 ^ t0;
		const uint64_t t5 = t3 & t4;
		const uint64_t t6 = x2 ^ x7;
		const uint64_t t7 = x6 & t6;
		const uint64_t t8 = t5 | t7;
		o7 = (t8 & d2);
		const uint64_t t9 = x6 ^ t1;
		const uint64_t t10 = t2 ^ t6;
		const uint64_t t11 = t9 | t10;
		const uint64_t t12 = x3 ^ t6;
		const uint64_t t13 = t11 & t12;
		const uint64_t t14 = x5 ^ t1;
		const uint64_t t15 = t13 ^ t14;
		o0 = (t15 & d0);
		const uint64_t t16 = x6 ^ t12;
		const uint64_t t17 = t16 | t8;
		const uint64_t t18 = t10 | t12;
		const uint64_t t19 = t17 ^ t18;
		o2 = (t19 & d3);
		const uint64_t t20 = t4 ^ t17;
		const uint64_t t21 = t13 & t20;
		const uint64_t t22 = x7 | t2;
		const uint64_t t23 = t11 & t22;
		const uint64_t t24 = t21 ^ t23;
		o1 = (t24 & d3);
		const uint64_t t25 = x3 ^ t10;
		const uint64_t t26 = t25 & t4;
		const uint64_t t27 = t14 & t23;
		const uint64_t t28 = t26 | t27;
		o1 |= (t28 & d4);
		const uint64_t t29 = t10 | t16;
		const uint64_t t30 = t0 ^ t29;
		const uint64_t t31 = x7 ^ t11;
		const uint64_t t32 = t26 | t31;
		const uint64_t t33 = t30 ^ t32;
		o1 |= (t33 & d1);
		const uint64_t t34 = t4 ^ t15;
		const uint64_t t35 = t34 | t19;
		const uint64_t t36 = x3 ^ t33;
		const uint64_t t37 = t35 ^ t36;
		o0 |= (t37 & d7);
		const uint64_t t38 = t31 ^ t35;
		const uint64_t t39 = t38 & t8;
		const uint64_t t40 = t5 ^ t9;
		const uint64_t t41 = t39 ^ t40;
		o3 = (t41 & d2);
		const uint64_t t42 = t14 ^ t18;
		const uint64_t t43 = t7 & t42;
		const uint64_t t44 = t25 & t33;
		const uint64_t t45 = t2 ^ t44;
		const uint64_t t46 = t43 ^ t45;
		o0 |= (t46 & d4);
		const uint64_t t47 = t31 ^ t44;
		const uint64_t t48 = t47 | t30;
		const uint64_t t49 = x6 ^ t13;
		const uint64_t t50 = t48 ^ t49;
		o3 |= (t50 & d6);
		const uint64_t t51 = t24 ^ t28;
		const uint64_t t52 = t51 | t47;
		const uint64_t t53 = t45 ^ t49;
		const uint64_t t54 = t52 ^ t53;
		o4 = (t54 & d2);
		const uint64_t t55 = t14 ^ t46;
		const uint64_t t56 = t55 & t11;
		const uint64_t t57 = t0 & t15;
		const uint64_t t58 = t56 ^ t57;
		o2 |= (t58 & d1);
		const uint64_t t59 = t20 | t52;
		const uint64_t t60 = t59 ^ t46;
		const uint64_t t61 = t32 ^ t56;
		const uint64_t t62 = t60 ^ t61;
		o2 |= (t62 & d7);
		const uint64_t t63 = t57 ^ t62;
		const uint64_t t64 = t63 | x5;
		const uint64_t t65 = t25 & t53;
		const uint64_t t66 = t64 ^ t65;
		o6 = (t66 & d2);
		const uint64_t t67 = t4 ^ t64;
		const uint64_t t68 = t67 | t0;
		const uint64_t t69 = t68 ^ t24;
		o4 |= (t69 & d4);
		const uint64_t t70 = t14 & t62;
		const uint64_t t71 = t31 ^ t65;
		const uint64_t t72 = t70 ^ t71;
		o4 |= (t72 & d1);
		const uint64_t t73 = t24 | t63;
		const uint64_t t74 = t73 ^ t34;
		const uint64_t t75 = t46 & t58;
		const uint64_t t76 = t74 ^ t75;
		o5 = (t76 & d3);
		const uint64_t t77 = x2 | t69;
		const uint64_t t78 = t77 | t39;
		const uint64_t t79 = t21 ^ t76;
		const uint64_t t80 = t78 ^ t79;
		o6 |= (t80 & d1);
		const uint64_t t81 = t2 | t30;
		const uint64_t t82 = t28 | t80;
		const uint64_t t83 = t81 ^ t82;
		o7 |= (t83 & d4);
		const uint64_t t84 = t6 ^ t54;
		const uint64_t t85 = t84 | t25;
		const uint64_t t86 = t12 & t83;
		const uint64_t t87 = t85 ^ t86;
		o0 |= (t87 & d5);
		const uint64_t t88 = x7 ^ t43;
		const uint64_t t89 = t88 | t84;
		const uint64_t t90 = t89 ^ t29;
		o0 |= (t90 & d1);
		const uint64_t t91 = t2 ^ t86;
		const uint64_t t92 = t19 | t52;
		const uint64_t t93 = t91 ^ t92;
		o7 |= (t93 & d0);
		const uint64_t t94 = t78 & t79;
		const uint64_t t95 = t94 ^ t45;
		const uint64_t t96 = t52 & t89;
		const uint64_t t97 = t95 ^ t96;
		o3 |= (t97 & d5);
		const uint64_t t98 = t3 ^ t73;
		const uint64_t t99 = t70 | t96;
		const uint64_t t100 = t98 ^ t99;
		o5 |= (t100 & d0);
		const uint64_t t101 = t92 ^ t99;
		const uint64_t t102 = t101 | t95;
		const uint64_t t103 = t102 ^ t68;
		o1 |= (t103 & d2);
		const uint64_t t104 = t74 | t101;
		const uint64_t t105 = t104 & t33;
		const uint64_t t106 = t105 ^ t54;
		o6 |= (t106 & d3);
		const uint64_t t107 = t0 ^ t105;
		const uint64_t t108 = t107 | x3;
		const uint64_t t109 = t108 ^ t89;
		o6 |= (t109 & d6);
		const uint64_t t110 = t58 & t66;
		const uint64_t t111 = t110 | t109;
		const uint64_t t112 = t111 ^ t84;
		o7 |= (t112 & d7);
		const uint64_t t113 = t4 ^ t95;
		const uint64_t t114 = t23 | t110;
		const uint64_t t115 = t113 ^ t114;
		o7 |= (t115 & d6);
		const uint64_t t116 = t2 | t24;
		const uint64_t t117 = t116 & t55;
		const uint64_t t118 = t117 ^ t115;
		o3 |= (t118 & d7);
		const uint64_t t119 = x2 & t12;
		const uint64_t t120 = t119 | t115;
		const uint64_t t121 = t120 ^ t77;
		o1 |= (t121 & d5);
		const uint64_t t122 = t49 & t53;
		const uint64_t t123 = t122 ^ t34;
		const uint64_t t124 = t39 | t49;
		const uint64_t t125 = t123 ^ t124;
		o4 |= (t125 & d6);
		const uint64_t t126 = t45 | t83;
		const uint64_t t127 = t96 ^ t125;
		const uint64_t t128 = t126 ^ t127;
		o4 |= (t128 & d5);
		const uint64_t t129 = t11 & t68;
		const uint64_t t130 = t84 | t123;
		const uint64_t t131 = t129 ^ t130;
		o7 |= (t131 & d5);
		const uint64_t t132 = t34 | t104;
		const uint64_t t133 = t132 ^ t127;
		const uint64_t t134 = t41 & t52;
		const uint64_t t135 = t133 ^ t134;
		o5 |= (t135 & d6);
		const uint64_t t136 = t54 | t100;
		const uint64_t t137 = t136 ^ t133;
		o0 |= (t137 & d3);
		const uint64_t t138 = t71 | t131;
		const uint64_t t139 = t138 ^ t99;
		const uint64_t t140 = t37 ^ t115;
		const uint64_t t141 = t139 ^ t140;
		o2 |= (t141 & d0);
		const uint64_t t142 = t15 ^ t83;
		const uint64_t t143 = t142 | t16;
		const uint64_t t144 = t143 ^ t139;
		o3 |= (t144 & d1);
		const uint64_t t145 = t11 ^ t100;
		const uint64_t t146 = t40 ^ t139;
		const uint64_t t147 = t145 ^ t146;
		o6 |= (t147 & d0);
		const uint64_t t148 = t102 & t140;
		const uint64_t t149 = x6 ^ t27;
		const uint64_t t150 = t148 ^ t149;
		o5 |= (t150 & d5);
		const uint64_t t151 = t58 ^ t84;
		const uint64_t t152 = t151 & t146;
		const uint64_t t153 = t152 ^ t141;
		o5 |= (t153 & d7);
		const uint64_t t154 = t140 & t142;
		const uint64_t t155 = x2 ^ t116;
		const uint64_t t156 = t154 ^ t155;
		o1 |= (t156 & d6);
		const uint64_t t157 = t25 ^ t146;
		const uint64_t t158 = t41 | t73;
		const uint64_t t159 = t157 ^ t158;
		o4 |= (t159 & d0);
		const uint64_t t160 = t132 ^ t146;
		const uint64_t t161 = t96 | t145;
		const uint64_t t162 = t160 ^ t161;
		o1 |= (t162 & d7);
		const uint64_t t163 = t19 | t153;
		const uint64_t t164 = t163 ^ t28;
		const uint64_t t165 = t124 ^ t138;
		const uint64_t t166 = t164 ^ t165;
		o4 |= (t166 & d3);
		const uint64_t t167 = t42 ^ t138;
		const uint64_t t168 = t8 & t164;
		const uint64_t t169 = t167 ^ t168;
		o2 |= (t169 & d4);
		const uint64_t t170 = t8 ^ t124;
		const uint64_t t171 = t151 & t164;
		const uint64_t t172 = t170 ^ t171;
		o5 |= (t172 & d1);
		const uint64_t t173 = t111 & t163;
		const uint64_t t174 = t28 ^ t116;
		const uint64_t t175 = t173 ^ t174;
		o6 |= (t175 & d4);
		const uint64_t t176 = t45 ^ t164;
		const uint64_t t177 = t176 ^ t114;
		const uint64_t t178 = t61 ^ t129;
		const uint64_t t179 = t177 ^ t178;
		o0 |= (t179 & d2);
		const uint64_t t180 = t31 ^ t177;
		const uint64_t t181 = x5 ^ t21;
		const uint64_t t182 = t180 ^ t181;
		o5 |= (t182 & d4);
		const uint64_t t183 = t126 & t180;
		const uint64_t t184 = t136 & t162;
		const uint64_t t185 = t183 ^ t184;
		o2 |= (t185 & d2);
		const uint64_t t186 = t24 & t124;
		const uint64_t t187 = t32 ^ t176;
		const uint64_t t188 = t186 ^ t187;
		o7 |= (t188 & d1);
		const uint64_t t189 = t88 ^ t183;
		const uint64_t t190 = t145 | t169;
		const uint64_t t191 = t189 ^ t190;
		o4 |= (t191 & d7);
		const uint64_t t192 = t45 | t187;
		const uint64_t t193 = x5 | t15;
		const uint64_t t194 = t192 ^ t193;
		o1 |= (t194 & d0);
		const uint64_t t195 = t51 ^ t82;
		const uint64_t t196 = t157 ^ t180;
		const uint64_t t197 = t195 ^ t196;
		o0 |= (t197 & d6);
		const uint64_t t198 = t164 & t191;
		const uint64_t t199 = t91 | t140;
		const uint64_t t200 = t198 ^ t199;
		o7 |= (t200 & d3);
		const uint64_t t201 = t142 & t198;
		const uint64_t t202 = t201 ^ t143;
		const uint64_t t203 = t41 ^ t148;
		const uint64_t t204 = t202 ^ t203;
		o2 |= (t204 & d5);
		const uint64_t t205 = t16 ^ t172;
		const uint64_t t206 = x2 | t202;
		const uint64_t t207 = t205 ^ t206;
		o2 |= (t207 & d6);
		const uint64_t t208 = t32 ^ t138;
		const uint64_t t209 = t35 ^ t203;
		const uint64_t t210 = t208 ^ t209;
		o3 |= (t210 & d3);
		const uint64_t t211 = t138 ^ t153;
		const uint64_t t212 = t211 | t148;
		const uint64_t t213 = t19 | t175;
		const uint64_t t214 = t212 ^ t213;
		o3 |= (t214 & d0);
		const uint64_t t215 = t25 ^ t210;
		const uint64_t t216 = t190 ^ t213;
		const uint64_t t217 = t215 ^ t216;
		o5 |= (t217 & d2);
		const uint64_t t218 = t3 ^ t113;
		const uint64_t t219 = t218 ^ t172;
		const uint64_t t220 = t51 | t196;
		const uint64_t t221 = t219 ^ t220;
		o6 |= (t221 & d7);
		const uint64_t t222 = t108 ^ t218;
		const uint64_t t223 = t160 ^ t211;
		const uint64_t t224 = t222 ^ t223;
		o6 |= (t224 & d5);
		const uint64_t t225 = t110 | t150;
		const uint64_t t226 = t225 & t140;
		const uint64_t t227 = t82 & t118;
		const uint64_t t228 = t226 ^ t227;
		o3 |= (t228 & d4);

		s[0] = o0;
		s[1] = o1;
		s[2] = o2;
		s[3] = o3;
		s[4] = o4;
		s[5] = o5;
		s[6] = o6;
		s[7] = o7;
	}

	// Clean-room bitsliced Kupyna SBox2 (364 GE (229 DAG + 15 decoder + 120 mux), {0,5,7} | Seed: 69283552)
	static inline void ct_kupyna_sbox2(uint64_t s[8])
	{
		const uint64_t x0 = s[0], x1 = s[1], x2 = s[2], x3 = s[3],
		               x4 = s[4], x5 = s[5], x6 = s[6], x7 = s[7];

		// 3-to-8 decoder (15 GE Universal)
		const uint64_t i0 = ~x0, i1 = ~x5, i2 = ~x7;
		const uint64_t n00 = i1 & i0, n01 = i1 & x0, n10 = x5 & i0, n11 = x5 & x0;
		const uint64_t d0 = i2 & n00, d1 = i2 & n01, d2 = i2 & n10, d3 = i2 & n11;
		const uint64_t d4 = x7 & n00, d5 = x7 & n01, d6 = x7 & n10, d7 = x7 & n11;

		uint64_t o0 = 0, o1 = 0, o2 = 0, o3 = 0, o4 = 0, o5 = 0, o6 = 0, o7 = 0;

		// 5->1 cofactor DAG (229 GE) with interleaved mux (120 GE)
		const uint64_t t0 = x1 & x4;
		const uint64_t t1 = x1 ^ x3;
		const uint64_t t2 = x4 ^ x6;
		const uint64_t t3 = x2 | t1;
		const uint64_t t4 = t2 ^ t3;
		const uint64_t t5 = x6 | t0;
		const uint64_t t6 = t4 ^ t5;
		const uint64_t t7 = x1 | t2;
		const uint64_t t8 = t6 & t7;
		o7 = (t8 & d2);
		const uint64_t t9 = t2 | t8;
		const uint64_t t10 = t7 ^ t9;
		const uint64_t t11 = x2 & t1;
		const uint64_t t12 = x4 & t3;
		const uint64_t t13 = t11 | t12;
		const uint64_t t14 = t10 ^ t13;
		o3 = (t14 & d6);
		const uint64_t t15 = t1 ^ t5;
		const uint64_t t16 = t7 & t15;
		const uint64_t t17 = x2 ^ t14;
		const uint64_t t18 = t16 | t17;
		const uint64_t t19 = x3 | x4;
		const uint64_t t20 = t18 ^ t19;
		o2 = (t20 & d5);
		const uint64_t t21 = x2 ^ x4;
		const uint64_t t22 = t21 ^ t20;
		const uint64_t t23 = x1 | x3;
		const uint64_t t24 = t22 ^ t23;
		o2 |= (t24 & d0);
		const uint64_t t25 = t1 | t14;
		const uint64_t t26 = t20 & t25;
		const uint64_t t27 = x3 | t4;
		const uint64_t t28 = x1 ^ t27;
		const uint64_t t29 = t26 ^ t28;
		o4 = (t29 & d7);
		const uint64_t t30 = t2 | t29;
		const uint64_t t31 = t30 ^ t21;
		const uint64_t t32 = ~t23;
		const uint64_t t33 = t31 ^ t32;
		o0 = (t33 & d6);
		const uint64_t t34 = t5 ^ t20;
		const uint64_t t35 = t34 & t29;
		const uint64_t t36 = t5 ^ t9;
		const uint64_t t37 = t35 ^ t36;
		o1 = (t37 & d3);
		const uint64_t t38 = t14 | t21;
		const uint64_t t39 = t38 & t35;
		const uint64_t t40 = t8 ^ t32;
		const uint64_t t41 = t39 ^ t40;
		o0 |= (t41 & d1);
		const uint64_t t42 = x2 | t40;
		const uint64_t t43 = t42 ^ t34;
		const uint64_t t44 = t25 ^ t32;
		const uint64_t t45 = t43 & t44;
		o1 |= (t45 & d4);
		const uint64_t t46 = t38 ^ t42;
		const uint64_t t47 = t46 | t33;
		const uint64_t t48 = t16 ^ t22;
		const uint64_t t49 = t47 ^ t48;
		o3 |= (t49 & d7);
		const uint64_t t50 = t29 ^ t44;
		const uint64_t t51 = t50 | t39;
		const uint64_t t52 = t13 | t46;
		const uint64_t t53 = t51 ^ t52;
		o4 |= (t53 & d5);
		const uint64_t t54 = t26 | t53;
		const uint64_t t55 = t54 | t9;
		const uint64_t t56 = t17 | t53;
		const uint64_t t57 = t55 ^ t56;
		o5 = (t57 & d2);
		const uint64_t t58 = x2 | t26;
		const uint64_t t59 = t58 ^ t51;
		const uint64_t t60 = t16 ^ t55;
		const uint64_t t61 = t59 ^ t60;
		o7 |= (t61 & d0);
		const uint64_t t62 = t51 | t61;
		const uint64_t t63 = t62 & t40;
		const uint64_t t64 = t63 ^ t55;
		o5 |= (t64 & d6);
		const uint64_t t65 = t8 & t63;
		const uint64_t t66 = t65 ^ t38;
		const uint64_t t67 = t17 ^ t61;
		const uint64_t t68 = t66 ^ t67;
		o0 |= (t68 & d4);
		const uint64_t t69 = t60 | t67;
		const uint64_t t70 = t30 ^ t54;
		const uint64_t t71 = t69 ^ t70;
		o4 |= (t71 & d3);
		const uint64_t t72 = t11 | t60;
		const uint64_t t73 = t72 | t61;
		const uint64_t t74 = t19 & t65;
		const uint64_t t75 = t73 ^ t74;
		o0 |= (t75 & d5);
		const uint64_t t76 = t50 ^ t72;
		const uint64_t t77 = t31 & t34;
		const uint64_t t78 = t76 ^ t77;
		o3 |= (t78 & d5);
		const uint64_t t79 = t11 | t36;
		const uint64_t t80 = t79 ^ t55;
		const uint64_t t81 = x4 & t78;
		const uint64_t t82 = t80 ^ t81;
		o1 |= (t82 & d5);
		const uint64_t t83 = t47 & t48;
		const uint64_t t84 = t16 | t79;
		const uint64_t t85 = t83 ^ t84;
		o2 |= (t85 & d1);
		const uint64_t t86 = t13 ^ t48;
		const uint64_t t87 = t86 & t68;
		const uint64_t t88 = t64 ^ t77;
		const uint64_t t89 = t87 ^ t88;
		o4 |= (t89 & d6);
		const uint64_t t90 = t35 ^ t74;
		const uint64_t t91 = t28 & t88;
		const uint64_t t92 = t90 ^ t91;
		o5 |= (t92 & d1);
		const uint64_t t93 = t4 | t89;
		const uint64_t t94 = t93 ^ t69;
		const uint64_t t95 = t24 | t31;
		const uint64_t t96 = t94 ^ t95;
		o6 = (t96 & d3);
		const uint64_t t97 = t33 & t93;
		const uint64_t t98 = t27 ^ t57;
		const uint64_t t99 = t97 ^ t98;
		o6 |= (t99 & d7);
		const uint64_t t100 = t33 ^ t54;
		const uint64_t t101 = t100 & t15;
		const uint64_t t102 = t4 ^ t83;
		const uint64_t t103 = t101 ^ t102;
		o5 |= (t103 & d4);
		const uint64_t t104 = t0 & t28;
		const uint64_t t105 = t98 & t101;
		const uint64_t t106 = t104 ^ t105;
		o5 |= (t106 & d0);
		const uint64_t t107 = t37 ^ t66;
		const uint64_t t108 = t107 & t68;
		const uint64_t t109 = t108 ^ t102;
		o7 |= (t109 & d3);
		const uint64_t t110 = t44 | t94;
		const uint64_t t111 = t110 & t17;
		const uint64_t t112 = t81 ^ t85;
		const uint64_t t113 = t111 ^ t112;
		o2 |= (t113 & d7);
		const uint64_t t114 = t30 ^ t106;
		const uint64_t t115 = t114 & t110;
		const uint64_t t116 = t115 ^ t97;
		o3 |= (t116 & d1);
		const uint64_t t117 = t43 | t56;
		const uint64_t t118 = t108 | t113;
		const uint64_t t119 = t117 ^ t118;
		o0 |= (t119 & d2);
		const uint64_t t120 = t48 ^ t113;
		const uint64_t t121 = t120 & t58;
		const uint64_t t122 = x3 ^ t4;
		const uint64_t t123 = t121 ^ t122;
		o7 |= (t123 & d7);
		const uint64_t t124 = t12 & t122;
		const uint64_t t125 = t69 ^ t108;
		const uint64_t t126 = t124 ^ t125;
		o4 |= (t126 & d0);
		const uint64_t t127 = ~t126;
		const uint64_t t128 = t127 | t112;
		const uint64_t t129 = t128 ^ t25;
		o1 |= (t129 & d2);
		const uint64_t t130 = t19 & t117;
		const uint64_t t131 = t130 & x1;
		const uint64_t t132 = t131 ^ t120;
		o6 |= (t132 & d4);
		const uint64_t t133 = t13 | t132;
		const uint64_t t134 = t133 | t29;
		const uint64_t t135 = t134 ^ t120;
		o6 |= (t135 & d0);
		const uint64_t t136 = t52 ^ t80;
		const uint64_t t137 = t136 & t120;
		const uint64_t t138 = t137 ^ t81;
		o3 |= (t138 & d0);
		const uint64_t t139 = t106 ^ t119;
		const uint64_t t140 = t66 | t128;
		const uint64_t t141 = t139 ^ t140;
		o3 |= (t141 & d3);
		const uint64_t t142 = t59 & t125;
		const uint64_t t143 = t31 ^ t82;
		const uint64_t t144 = t142 ^ t143;
		o2 |= (t144 & d4);
		const uint64_t t145 = t25 ^ t29;
		const uint64_t t146 = t145 & t113;
		const uint64_t t147 = t101 ^ t133;
		const uint64_t t148 = t146 ^ t147;
		o4 |= (t148 & d4);
		const uint64_t t149 = t94 ^ t146;
		const uint64_t t150 = t149 ^ t112;
		o2 |= (t150 & d6);
		const uint64_t t151 = t86 | t148;
		const uint64_t t152 = t83 & t149;
		const uint64_t t153 = t151 ^ t152;
		o1 |= (t153 & d7);
		const uint64_t t154 = t120 ^ t150;
		const uint64_t t155 = t63 & t100;
		const uint64_t t156 = t154 | t155;
		o6 |= (t156 & d1);
		const uint64_t t157 = t15 | t155;
		const uint64_t t158 = t52 | t113;
		const uint64_t t159 = t157 ^ t158;
		o1 |= (t159 & d1);
		const uint64_t t160 = t41 & t144;
		const uint64_t t161 = t160 | t106;
		const uint64_t t162 = ~t153;
		const uint64_t t163 = t161 ^ t162;
		o0 |= (t163 & d3);
		const uint64_t t164 = t77 & t78;
		const uint64_t t165 = t50 ^ t161;
		const uint64_t t166 = t164 ^ t165;
		o6 |= (t166 & d6);
		const uint64_t t167 = t11 ^ t115;
		const uint64_t t168 = t32 | t163;
		const uint64_t t169 = t167 ^ t168;
		o7 |= (t169 & d1);
		const uint64_t t170 = t94 | t160;
		const uint64_t t171 = t32 ^ t62;
		const uint64_t t172 = t170 ^ t171;
		o6 |= (t172 & d5);
		const uint64_t t173 = t1 ^ t151;
		const uint64_t t174 = t173 | t35;
		const uint64_t t175 = t22 ^ t125;
		const uint64_t t176 = t174 ^ t175;
		o4 |= (t176 & d1);
		const uint64_t t177 = t65 ^ t175;
		const uint64_t t178 = t177 & t62;
		const uint64_t t179 = t178 ^ t2;
		o1 |= (t179 & d6);
		const uint64_t t180 = t68 ^ t174;
		const uint64_t t181 = t98 | t146;
		const uint64_t t182 = t180 ^ t181;
		o3 |= (t182 & d2);
		const uint64_t t183 = t33 & t176;
		const uint64_t t184 = t44 & t117;
		const uint64_t t185 = t183 ^ t184;
		o5 |= (t185 & d5);
		const uint64_t t186 = t66 ^ t136;
		const uint64_t t187 = t186 | t23;
		const uint64_t t188 = t118 ^ t156;
		const uint64_t t189 = t187 ^ t188;
		o2 |= (t189 & d2);
		const uint64_t t190 = x6 ^ t150;
		const uint64_t t191 = t126 | t189;
		const uint64_t t192 = t190 ^ t191;
		o5 |= (t192 & d7);
		const uint64_t t193 = t163 | t175;
		const uint64_t t194 = t13 | t190;
		const uint64_t t195 = t193 & t194;
		o3 |= (t195 & d4);
		const uint64_t t196 = t18 & t177;
		const uint64_t t197 = t171 | t188;
		const uint64_t t198 = t196 ^ t197;
		o5 |= (t198 & d3);
		const uint64_t t199 = t131 ^ t186;
		const uint64_t t200 = t54 ^ t82;
		const uint64_t t201 = t199 ^ t200;
		o1 |= (t201 & d0);
		const uint64_t t202 = t9 ^ t140;
		const uint64_t t203 = t202 ^ t22;
		const uint64_t t204 = t48 | t179;
		const uint64_t t205 = t203 ^ t204;
		o2 |= (t205 & d3);
		const uint64_t t206 = t125 ^ t181;
		const uint64_t t207 = t92 ^ t203;
		const uint64_t t208 = t206 ^ t207;
		o0 |= (t208 & d0);
		const uint64_t t209 = t128 ^ t206;
		const uint64_t t210 = t209 & t110;
		const uint64_t t211 = ~t210;
		o4 |= (t211 & d2);
		const uint64_t t212 = t167 ^ t180;
		const uint64_t t213 = t212 ^ t119;
		const uint64_t t214 = t21 | t40;
		const uint64_t t215 = t213 ^ t214;
		o7 |= (t215 & d4);
		const uint64_t t216 = t171 ^ t212;
		const uint64_t t217 = t160 ^ t206;
		const uint64_t t218 = t216 ^ t217;
		o6 |= (t218 & d2);
		const uint64_t t219 = t6 ^ t215;
		const uint64_t t220 = t195 | t217;
		const uint64_t t221 = t219 ^ t220;
		o7 |= (t221 & d6);
		const uint64_t t222 = t171 & t176;
		const uint64_t t223 = t222 ^ t184;
		const uint64_t t224 = t43 ^ t197;
		const uint64_t t225 = t223 ^ t224;
		o0 |= (t225 & d7);
		const uint64_t t226 = t44 ^ t223;
		const uint64_t t227 = t109 ^ t219;
		const uint64_t t228 = t226 ^ t227;
		o7 |= (t228 & d5);

		s[0] = o0;
		s[1] = o1;
		s[2] = o2;
		s[3] = o3;
		s[4] = o4;
		s[5] = o5;
		s[6] = o6;
		s[7] = o7;
	}

	// Clean-room bitsliced Kupyna SBox3 (363 GE (228 DAG + 15 decoder + 120 mux), {3,4,6} | Seed: 58540471)
	static inline void ct_kupyna_sbox3(uint64_t s[8])
	{
		const uint64_t x0 = s[0], x1 = s[1], x2 = s[2], x3 = s[3],
		               x4 = s[4], x5 = s[5], x6 = s[6], x7 = s[7];

		// 3-to-8 decoder (15 GE Universal)
		const uint64_t i0 = ~x3, i1 = ~x4, i2 = ~x6;
		const uint64_t n00 = i1 & i0, n01 = i1 & x3, n10 = x4 & i0, n11 = x4 & x3;
		const uint64_t d0 = i2 & n00, d1 = i2 & n01, d2 = i2 & n10, d3 = i2 & n11;
		const uint64_t d4 = x6 & n00, d5 = x6 & n01, d6 = x6 & n10, d7 = x6 & n11;

		uint64_t o0 = 0, o1 = 0, o2 = 0, o3 = 0, o4 = 0, o5 = 0, o6 = 0, o7 = 0;

		// 5->1 cofactor DAG (228 GE) with interleaved mux (120 GE)
		const uint64_t t0 = x0 ^ x5;
		const uint64_t t1 = x1 ^ x2;
		const uint64_t t2 = t0 | t1;
		const uint64_t t3 = x1 ^ x5;
		const uint64_t t4 = t2 & t3;
		const uint64_t t5 = x2 & x5;
		const uint64_t t6 = x7 ^ t5;
		const uint64_t t7 = t4 | t6;
		o1 = (t7 & d4);
		const uint64_t t8 = x0 ^ t2;
		const uint64_t t9 = x2 ^ t4;
		const uint64_t t10 = t8 | t9;
		const uint64_t t11 = x0 & t3;
		const uint64_t t12 = t4 ^ t6;
		const uint64_t t13 = t11 | t12;
		const uint64_t t14 = t10 & t13;
		o5 = (t14 & d1);
		const uint64_t t15 = t8 ^ t13;
		const uint64_t t16 = ~t1;
		const uint64_t t17 = t15 | t16;
		const uint64_t t18 = x2 ^ t14;
		const uint64_t t19 = x7 | t18;
		const uint64_t t20 = t17 ^ t19;
		o6 = (t20 & d5);
		const uint64_t t21 = x0 & t7;
		const uint64_t t22 = t9 | t16;
		const uint64_t t23 = t21 ^ t22;
		const uint64_t t24 = x7 & t18;
		const uint64_t t25 = t23 | t24;
		const uint64_t t26 = t25 ^ t15;
		o3 = (t26 & d0);
		const uint64_t t27 = t1 & t3;
		const uint64_t t28 = t27 ^ t8;
		const uint64_t t29 = t12 | t23;
		const uint64_t t30 = t28 ^ t29;
		o1 |= (t30 & d2);
		const uint64_t t31 = x0 ^ t7;
		const uint64_t t32 = t31 | x5;
		const uint64_t t33 = t21 | t30;
		const uint64_t t34 = t32 ^ t33;
		o5 |= (t34 & d7);
		const uint64_t t35 = t11 | t34;
		const uint64_t t36 = t35 ^ t25;
		const uint64_t t37 = x2 | x7;
		const uint64_t t38 = t36 ^ t37;
		o3 |= (t38 & d4);
		const uint64_t t39 = t24 ^ t36;
		const uint64_t t40 = t39 & t13;
		const uint64_t t41 = x2 ^ t21;
		const uint64_t t42 = t40 ^ t41;
		o5 |= (t42 & d3);
		const uint64_t t43 = t17 ^ t28;
		const uint64_t t44 = t43 | t31;
		const uint64_t t45 = t23 ^ t39;
		const uint64_t t46 = t44 ^ t45;
		o2 = (t46 & d5);
		const uint64_t t47 = x5 ^ t20;
		const uint64_t t48 = t47 & t9;
		const uint64_t t49 = t15 ^ t41;
		const uint64_t t50 = t48 ^ t49;
		o4 = (t50 & d5);
		const uint64_t t51 = t28 | t47;
		const uint64_t t52 = t51 ^ t36;
		const uint64_t t53 = t16 ^ t31;
		const uint64_t t54 = t52 ^ t53;
		o6 |= (t54 & d2);
		const uint64_t t55 = t39 & t42;
		const uint64_t t56 = t55 | t51;
		const uint64_t t57 = t28 ^ t50;
		const uint64_t t58 = t56 ^ t57;
		o4 |= (t58 & d4);
		const uint64_t t59 = t0 & t37;
		const uint64_t t60 = t59 & t54;
		const uint64_t t61 = t20 & t39;
		const uint64_t t62 = t60 ^ t61;
		o7 = (t62 & d0);
		const uint64_t t63 = t8 | t60;
		const uint64_t t64 = t63 ^ t46;
		const uint64_t t65 = t11 ^ t47;
		const uint64_t t66 = t64 ^ t65;
		o2 |= (t66 & d1);
		const uint64_t t67 = t36 | t64;
		const uint64_t t68 = t51 | t53;
		const uint64_t t69 = t67 ^ t68;
		o0 = (t69 & d6);
		const uint64_t t70 = t0 ^ t36;
		const uint64_t t71 = t37 & t66;
		const uint64_t t72 = t70 ^ t71;
		o6 |= (t72 & d7);
		const uint64_t t73 = t19 & t67;
		const uint64_t t74 = t10 & t51;
		const uint64_t t75 = t73 ^ t74;
		o7 |= (t75 & d2);
		const uint64_t t76 = t41 | t66;
		const uint64_t t77 = t25 | t34;
		const uint64_t t78 = t76 ^ t77;
		o1 |= (t78 & d7);
		const uint64_t t79 = t42 | t75;
		const uint64_t t80 = t79 ^ t23;
		const uint64_t t81 = t1 ^ t26;
		const uint64_t t82 = t80 ^ t81;
		o3 |= (t82 & d7);
		const uint64_t t83 = x0 | t55;
		const uint64_t t84 = t32 | t80;
		const uint64_t t85 = t83 ^ t84;
		o5 |= (t85 & d2);
		const uint64_t t86 = x1 & t2;
		const uint64_t t87 = t86 | t27;
		const uint64_t t88 = t17 ^ t79;
		const uint64_t t89 = t87 ^ t88;
		o3 |= (t89 & d5);
		const uint64_t t90 = t26 | t86;
		const uint64_t t91 = t62 | t64;
		const uint64_t t92 = t90 ^ t91;
		o7 |= (t92 & d4);
		const uint64_t t93 = x5 ^ t64;
		const uint64_t t94 = t93 | t6;
		const uint64_t t95 = t41 ^ t90;
		const uint64_t t96 = t94 ^ t95;
		o5 |= (t96 & d6);
		const uint64_t t97 = t32 ^ t72;
		const uint64_t t98 = t40 | t94;
		const uint64_t t99 = t97 ^ t98;
		o2 |= (t99 & d2);
		const uint64_t t100 = t54 & t97;
		const uint64_t t101 = t38 & t51;
		const uint64_t t102 = t100 ^ t101;
		o2 |= (t102 & d6);
		const uint64_t t103 = t5 ^ t11;
		const uint64_t t104 = t103 & t54;
		const uint64_t t105 = t104 ^ t96;
		o0 |= (t105 & d7);
		const uint64_t t106 = t37 & t82;
		const uint64_t t107 = t106 | t73;
		const uint64_t t108 = t59 & t65;
		const uint64_t t109 = t107 ^ t108;
		o7 |= (t109 & d6);
		const uint64_t t110 = t2 & t45;
		const uint64_t t111 = t53 ^ t107;
		const uint64_t t112 = t110 ^ t111;
		o5 |= (t112 & d0);
		const uint64_t t113 = t74 ^ t107;
		const uint64_t t114 = t22 & t101;
		const uint64_t t115 = t113 ^ t114;
		o7 |= (t115 & d3);
		const uint64_t t116 = t82 & t112;
		const uint64_t t117 = t116 | t5;
		const uint64_t t118 = t27 | t50;
		const uint64_t t119 = t117 ^ t118;
		o2 |= (t119 & d3);
		const uint64_t t120 = t57 & t118;
		const uint64_t t121 = t0 ^ t109;
		const uint64_t t122 = t120 ^ t121;
		o0 |= (t122 & d0);
		const uint64_t t123 = t41 ^ t93;
		const uint64_t t124 = t123 | t48;
		const uint64_t t125 = t124 ^ t116;
		o1 |= (t125 & d5);
		const uint64_t t126 = t29 ^ t101;
		const uint64_t t127 = t24 | t121;
		const uint64_t t128 = t126 ^ t127;
		o1 |= (t128 & d3);
		const uint64_t t129 = t62 ^ t102;
		const uint64_t t130 = t129 | t74;
		const uint64_t t131 = t15 & t54;
		const uint64_t t132 = t130 ^ t131;
		o3 |= (t132 & d6);
		const uint64_t t133 = t114 ^ t131;
		const uint64_t t134 = t28 ^ t123;
		const uint64_t t135 = t133 ^ t134;
		o6 |= (t135 & d4);
		const uint64_t t136 = t47 & t109;
		const uint64_t t137 = t3 | t131;
		const uint64_t t138 = t136 ^ t137;
		o0 |= (t138 & d1);
		const uint64_t t139 = t34 ^ t132;
		const uint64_t t140 = t115 | t117;
		const uint64_t t141 = t139 ^ t140;
		o7 |= (t141 & d7);
		const uint64_t t142 = t39 ^ t140;
		const uint64_t t143 = t142 | t121;
		const uint64_t t144 = t22 | t66;
		const uint64_t t145 = t143 ^ t144;
		o7 |= (t145 & d1);
		const uint64_t t146 = t75 & t143;
		const uint64_t t147 = t48 ^ t120;
		const uint64_t t148 = t146 ^ t147;
		o6 |= (t148 & d3);
		const uint64_t t149 = t95 & t147;
		const uint64_t t150 = t48 ^ t119;
		const uint64_t t151 = t149 ^ t150;
		o6 |= (t151 & d6);
		const uint64_t t152 = t10 ^ t142;
		const uint64_t t153 = t152 | x0;
		const uint64_t t154 = t153 ^ t116;
		o1 |= (t154 & d1);
		const uint64_t t155 = t12 ^ t80;
		const uint64_t t156 = t28 | t142;
		const uint64_t t157 = t155 ^ t156;
		o5 |= (t157 & d4);
		const uint64_t t158 = t42 & t81;
		const uint64_t t159 = t158 | t99;
		const uint64_t t160 = t32 & t115;
		const uint64_t t161 = t159 ^ t160;
		o0 |= (t161 & d2);
		const uint64_t t162 = t23 ^ t109;
		const uint64_t t163 = x5 | t158;
		const uint64_t t164 = t162 ^ t163;
		o4 |= (t164 & d1);
		const uint64_t t165 = t96 & t137;
		const uint64_t t166 = t105 | t163;
		const uint64_t t167 = t165 ^ t166;
		o5 |= (t167 & d5);
		const uint64_t t168 = t136 ^ t159;
		const uint64_t t169 = t10 & t154;
		const uint64_t t170 = t168 ^ t169;
		o1 |= (t170 & d0);
		const uint64_t t171 = t53 ^ t142;
		const uint64_t t172 = t171 ^ t34;
		const uint64_t t173 = t102 & t126;
		const uint64_t t174 = t172 ^ t173;
		o1 |= (t174 & d6);
		const uint64_t t175 = t72 ^ t172;
		const uint64_t t176 = t175 ^ t162;
		o4 |= (t176 & d6);
		const uint64_t t177 = t123 | t175;
		const uint64_t t178 = t31 ^ t43;
		const uint64_t t179 = t177 & t178;
		o3 |= (t179 & d1);
		const uint64_t t180 = t115 ^ t175;
		const uint64_t t181 = t87 | t111;
		const uint64_t t182 = t180 ^ t181;
		o0 |= (t182 & d5);
		const uint64_t t183 = t109 ^ t158;
		const uint64_t t184 = t183 & t89;
		const uint64_t t185 = t184 ^ t179;
		o2 |= (t185 & d7);
		const uint64_t t186 = t141 ^ t175;
		const uint64_t t187 = t186 & t81;
		const uint64_t t188 = t187 ^ t163;
		o6 |= (t188 & d1);
		const uint64_t t189 = t170 | t179;
		const uint64_t t190 = t35 & t181;
		const uint64_t t191 = t189 ^ t190;
		o6 |= (t191 & d0);
		const uint64_t t192 = t72 ^ t179;
		const uint64_t t193 = t101 & t118;
		const uint64_t t194 = t192 ^ t193;
		o4 |= (t194 & d2);
		const uint64_t t195 = t162 | t189;
		const uint64_t t196 = t12 | t191;
		const uint64_t t197 = t195 & t196;
		o0 |= (t197 & d3);
		const uint64_t t198 = t80 | t175;
		const uint64_t t199 = t182 ^ t196;
		const uint64_t t200 = t198 ^ t199;
		o7 |= (t200 & d5);
		const uint64_t t201 = t170 & t183;
		const uint64_t t202 = t201 | t122;
		const uint64_t t203 = t145 ^ t196;
		const uint64_t t204 = t202 ^ t203;
		o2 |= (t204 & d0);
		const uint64_t t205 = t142 ^ t202;
		const uint64_t t206 = t29 ^ t120;
		const uint64_t t207 = t205 ^ t206;
		o4 |= (t207 & d3);
		const uint64_t t208 = t31 & t50;
		const uint64_t t209 = t208 ^ t73;
		const uint64_t t210 = t34 & t55;
		const uint64_t t211 = t209 ^ t210;
		o3 |= (t211 & d2);
		const uint64_t t212 = t205 ^ t209;
		const uint64_t t213 = t112 | t204;
		const uint64_t t214 = t212 ^ t213;
		o2 |= (t214 & d4);
		const uint64_t t215 = t146 ^ t203;
		const uint64_t t216 = t21 | t212;
		const uint64_t t217 = t215 ^ t216;
		o4 |= (t217 & d7);
		const uint64_t t218 = x0 | t183;
		const uint64_t t219 = t218 & t29;
		const uint64_t t220 = t122 | t178;
		const uint64_t t221 = t219 ^ t220;
		o0 |= (t221 & d4);
		const uint64_t t222 = t53 & t167;
		const uint64_t t223 = t195 ^ t219;
		const uint64_t t224 = t222 ^ t223;
		o4 |= (t224 & d0);
		const uint64_t t225 = t90 & t172;
		const uint64_t t226 = t65 ^ t222;
		const uint64_t t227 = t225 ^ t226;
		o3 |= (t227 & d3);

		s[0] = o0;
		s[1] = o1;
		s[2] = o2;
		s[3] = o3;
		s[4] = o4;
		s[5] = o5;
		s[6] = o6;
		s[7] = o7;
	}

	static inline void ct_add_const_p_bs(uint64_t bp[8], uint64_t r, bool upper_slice)
	{
		bp[0] ^= (0ull - ((r >> 0) & 1ull)) & 0xffull;
		bp[1] ^= (0ull - ((r >> 1) & 1ull)) & 0xffull;
		bp[2] ^= (0ull - ((r >> 2) & 1ull)) & 0xffull;
		bp[3] ^= (0ull - ((r >> 3) & 1ull)) & 0xffull;
		bp[4] ^= 0xaaull;
		bp[5] ^= 0xccull;
		bp[6] ^= 0xf0ull;
		if (upper_slice)
			bp[7] ^= 0xffull;
	}

	// Bitsliced modulo-2^64 constant addition for Q using 3-stage Kogge-Stone byte carry prefix.
	// high_bit7 is true only for slice 0 (cols 0..7) of R=16.
	static inline void ct_add_const_q_bs(uint64_t bp[8], uint64_t r, bool high_bit7)
	{
		uint64_t K[8];
		K[0] = 0x00000000000000ffull | (((0ull - ((r >> 0) & 1ull)) & 0xffull) << 56);
		K[1] = 0x00000000000000ffull | (((0ull - ((r >> 1) & 1ull)) & 0xffull) << 56);
		K[2] = (((0ull - ((r >> 2) & 1ull)) & 0xffull) << 56);
		K[3] = (((0ull - ((r >> 3) & 1ull)) & 0xffull) << 56);
		K[4] = 0x55ffffffffffffffull;
		K[5] = 0x33ffffffffffffffull;
		K[6] = 0x0fffffffffffffffull;
		K[7] = high_bit7 ? 0xffffffffffffffffull : 0x00ffffffffffffffull;

		uint64_t S[8];
		S[0] = bp[0] ^ K[0];
		uint64_t c = bp[0] & K[0];
		for (int b = 1; b < 8; ++b)
		{
			const uint64_t axb = bp[b] ^ K[b];
			S[b] = axb ^ c;
			c = (bp[b] & K[b]) | (axb & c);
		}

		uint64_t P = S[0] & S[1] & S[2] & S[3] & S[4] & S[5] & S[6] & S[7];
		uint64_t G = c;
		G |= P & (G << 8);  P &= (P << 8);
		G |= P & (G << 16); P &= (P << 16);
		G |= P & (G << 32);

		uint64_t k = G << 8;
		for (int b = 0; b < 7; ++b)
		{
			bp[b] = S[b] ^ k;
			k &= S[b];
		}
		bp[7] = S[7] ^ k;
	}

	static inline void ct_sub_bytes_1slice(uint64_t s[8])
	{
		uint64_t t0[8], t1[8], t2[8], t3[8];
		for (int b = 0; b < 8; ++b)
			t0[b] = t1[b] = t2[b] = t3[b] = s[b];
		ct_kupyna_sbox0(t0);
		ct_kupyna_sbox1(t1);
		ct_kupyna_sbox2(t2);
		ct_kupyna_sbox3(t3);
		for (int b = 0; b < 8; ++b)
		{
			s[b] = (t0[b] & 0x000000ff000000ffull)
				| (t1[b] & 0x0000ff000000ff00ull)
				| (t2[b] & 0x00ff000000ff0000ull)
				| (t3[b] & 0xff000000ff000000ull);
		}
	}

	static inline void ct_sub_bytes_2slice(uint64_t a[8], uint64_t c[8])
	{
		for (int b = 0; b < 8; ++b)
			delta_swap_64(a[b], c[b], 16, 0x0000ffff0000ffffull);

		uint64_t t0[8], t1[8], t2[8], t3[8];
		for (int b = 0; b < 8; ++b)
		{
			t0[b] = t1[b] = a[b];
			t2[b] = t3[b] = c[b];
		}
		ct_kupyna_sbox0(t0);
		ct_kupyna_sbox1(t1);
		ct_kupyna_sbox2(t2);
		ct_kupyna_sbox3(t3);

		for (int b = 0; b < 8; ++b)
		{
			a[b] = (t0[b] & 0x00ff00ff00ff00ffull) | (t1[b] & 0xff00ff00ff00ff00ull);
			c[b] = (t2[b] & 0x00ff00ff00ff00ffull) | (t3[b] & 0xff00ff00ff00ff00ull);
			delta_swap_64(a[b], c[b], 16, 0x0000ffff0000ffffull);
		}
	}

	static inline void ct_sub_bytes_4slice(uint64_t p0[8], uint64_t p1[8], uint64_t q0[8], uint64_t q1[8])
	{
		for (int b = 0; b < 8; ++b)
		{
			delta_swap_64(p0[b], q0[b], 16, 0x0000ffff0000ffffull);
			delta_swap_64(p1[b], q1[b], 16, 0x0000ffff0000ffffull);
			delta_swap_64(p0[b], p1[b],  8, 0x00ff00ff00ff00ffull);
			delta_swap_64(q0[b], q1[b],  8, 0x00ff00ff00ff00ffull);
		}
		ct_kupyna_sbox0(p0);
		ct_kupyna_sbox1(p1);
		ct_kupyna_sbox2(q0);
		ct_kupyna_sbox3(q1);
		for (int b = 0; b < 8; ++b)
		{
			delta_swap_64(p0[b], p1[b],  8, 0x00ff00ff00ff00ffull);
			delta_swap_64(q0[b], q1[b],  8, 0x00ff00ff00ff00ffull);
			delta_swap_64(p0[b], q0[b], 16, 0x0000ffff0000ffffull);
			delta_swap_64(p1[b], q1[b], 16, 0x0000ffff0000ffffull);
		}
	}

	static inline void ct_shift_bytes_bs_8(uint64_t bp[8])
	{
		for (int b = 0; b < 8; ++b)
		{
			uint64_t w = bp[b];
			const uint64_t hi = w & 0xffffffff00000000ull;
			w = (w & 0x00000000ffffffffull) | ((hi << 4) & 0xf0f0f0f000000000ull) | ((hi >> 4) & 0x0f0f0f0f00000000ull);
			const uint64_t t2 = w & 0xffff0000ffff0000ull;
			w = (w & 0x0000ffff0000ffffull) | ((t2 << 2) & 0xfcfc0000fcfc0000ull) | ((t2 >> 6) & 0x0303000003030000ull);
			const uint64_t t1 = w & 0xff00ff00ff00ff00ull;
			w = (w & 0x00ff00ff00ff00ffull) | ((t1 << 1) & 0xfe00fe00fe00fe00ull) | ((t1 >> 7) & 0x0100010001000100ull);
			bp[b] = w;
		}
	}

	static inline void ct_shift_bytes_bs_16(uint64_t a[8], uint64_t c[8])
	{
		for (int b = 0; b < 8; ++b)
		{
			uint64_t wa = a[b];
			uint64_t wc = c[b];
			delta_swap_64(wa, wc, 0, 0xff00000000000000ull);
			{
				const uint64_t ma = wa & 0x00ffffff00000000ull;
				const uint64_t mc = wc & 0x00ffffff00000000ull;
				wa = (wa & ~0x00ffffff00000000ull) | ((ma << 4) & 0x00f0f0f000000000ull) | ((mc >> 4) & 0x000f0f0f00000000ull);
				wc = (wc & ~0x00ffffff00000000ull) | ((mc << 4) & 0x00f0f0f000000000ull) | ((ma >> 4) & 0x000f0f0f00000000ull);
			}
			{
				const uint64_t ma = wa & 0xffff0000ffff0000ull;
				const uint64_t mc = wc & 0xffff0000ffff0000ull;
				wa = (wa & 0x0000ffff0000ffffull) | ((ma << 2) & 0xfcfc0000fcfc0000ull) | ((mc >> 6) & 0x0303000003030000ull);
				wc = (wc & 0x0000ffff0000ffffull) | ((mc << 2) & 0xfcfc0000fcfc0000ull) | ((ma >> 6) & 0x0303000003030000ull);
			}
			{
				const uint64_t ma = wa & 0xff00ff00ff00ff00ull;
				const uint64_t mc = wc & 0xff00ff00ff00ff00ull;
				wa = (wa & 0x00ff00ff00ff00ffull) | ((ma << 1) & 0xfe00fe00fe00fe00ull) | ((mc >> 7) & 0x0100010001000100ull);
				wc = (wc & 0x00ff00ff00ff00ffull) | ((mc << 1) & 0xfe00fe00fe00fe00ull) | ((ma >> 7) & 0x0100010001000100ull);
			}
			a[b] = wa;
			c[b] = wc;
		}
	}

	static inline void ct_mix_columns_bs(uint64_t bp[8])
	{
		uint64_t x2[8], x4[8], x8[8];
		for (int b = 0; b < 8; ++b) x2[b] = bp[b];
		ct_xtime_bs<0x1d>(x2);
		for (int b = 0; b < 8; ++b) x4[b] = x2[b];
		ct_xtime_bs<0x1d>(x4);
		for (int b = 0; b < 8; ++b) x8[b] = x4[b];
		ct_xtime_bs<0x1d>(x8);

		for (int b = 0; b < 8; ++b)
		{
			const uint64_t a  = bp[b];
			const uint64_t b2 = x2[b];
			const uint64_t c4 = x4[b];
			const uint64_t d8 = x8[b];
			const uint64_t t01 = a ^ rotate_right(a, 8);
			const uint64_t u   = b2 ^ c4;
			uint64_t s = t01 ^ rotate_right(t01 ^ c4, 16);
			s ^= rotate_right(u ^ rotate_right(u ^ a, 8), 40);
			s ^= rotate_right(d8, 32) ^ rotate_right(c4, 56);
			bp[b] = s;
		}
	}

	template<int R>
	struct ct_kupyna_impl;

	template<>
	struct ct_kupyna_impl<8>
	{
		static inline void transform(uint64_t* h, const uint64_t* m)
		{
			uint64_t bpP[8], bpQ[8];
			for (int c = 0; c < 8; ++c)
			{
				bpP[c] = h[c] ^ m[c];
				bpQ[c] = m[c];
			}
			to_bitplanes_64(bpP);
			to_bitplanes_64(bpQ);

			for (uint64_t r = 0; r < 10; ++r)
			{
				ct_add_const_p_bs(bpP, r, false);
				ct_add_const_q_bs(bpQ, r, false);
				ct_sub_bytes_2slice(bpP, bpQ);
				ct_shift_bytes_bs_8(bpP);
				ct_shift_bytes_bs_8(bpQ);
				ct_mix_columns_bs(bpP);
				ct_mix_columns_bs(bpQ);
			}

			from_bitplanes_64(bpP);
			from_bitplanes_64(bpQ);
			for (int c = 0; c < 8; ++c)
				h[c] ^= bpP[c] ^ bpQ[c];
		}

		static inline void outputTransform(uint64_t* h)
		{
			uint64_t bpP[8];
			for (int c = 0; c < 8; ++c)
				bpP[c] = h[c];
			to_bitplanes_64(bpP);

			for (uint64_t r = 0; r < 10; ++r)
			{
				ct_add_const_p_bs(bpP, r, false);
				ct_sub_bytes_1slice(bpP);
				ct_shift_bytes_bs_8(bpP);
				ct_mix_columns_bs(bpP);
			}

			from_bitplanes_64(bpP);
			for (int c = 0; c < 8; ++c)
				h[c] ^= bpP[c];
		}
	};

	template<>
	struct ct_kupyna_impl<16>
	{
		static inline void transform(uint64_t* h, const uint64_t* m)
		{
			uint64_t bpP0[8], bpP1[8], bpQ0[8], bpQ1[8];
			for (int c = 0; c < 8; ++c)
			{
				bpP0[c] = h[c]     ^ m[c];
				bpP1[c] = h[c + 8] ^ m[c + 8];
				bpQ0[c] = m[c];
				bpQ1[c] = m[c + 8];
			}
			to_bitplanes_64(bpP0);
			to_bitplanes_64(bpP1);
			to_bitplanes_64(bpQ0);
			to_bitplanes_64(bpQ1);

			for (uint64_t r = 0; r < 14; ++r)
			{
				ct_add_const_p_bs(bpP0, r, false);
				ct_add_const_p_bs(bpP1, r, true);
				ct_add_const_q_bs(bpQ0, r, true);
				ct_add_const_q_bs(bpQ1, r, false);
				ct_sub_bytes_4slice(bpP0, bpP1, bpQ0, bpQ1);
				ct_shift_bytes_bs_16(bpP0, bpP1);
				ct_shift_bytes_bs_16(bpQ0, bpQ1);
				ct_mix_columns_bs(bpP0);
				ct_mix_columns_bs(bpP1);
				ct_mix_columns_bs(bpQ0);
				ct_mix_columns_bs(bpQ1);
			}

			from_bitplanes_64(bpP0);
			from_bitplanes_64(bpP1);
			from_bitplanes_64(bpQ0);
			from_bitplanes_64(bpQ1);
			for (int c = 0; c < 8; ++c)
			{
				h[c]     ^= bpP0[c] ^ bpQ0[c];
				h[c + 8] ^= bpP1[c] ^ bpQ1[c];
			}
		}

		static inline void outputTransform(uint64_t* h)
		{
			uint64_t bpP0[8], bpP1[8];
			for (int c = 0; c < 8; ++c)
			{
				bpP0[c] = h[c];
				bpP1[c] = h[c + 8];
			}
			to_bitplanes_64(bpP0);
			to_bitplanes_64(bpP1);

			for (uint64_t r = 0; r < 14; ++r)
			{
				ct_add_const_p_bs(bpP0, r, false);
				ct_add_const_p_bs(bpP1, r, true);
				ct_sub_bytes_2slice(bpP0, bpP1);
				ct_shift_bytes_bs_16(bpP0, bpP1);
				ct_mix_columns_bs(bpP0);
				ct_mix_columns_bs(bpP1);
			}

			from_bitplanes_64(bpP0);
			from_bitplanes_64(bpP1);
			for (int c = 0; c < 8; ++c)
			{
				h[c]     ^= bpP0[c];
				h[c + 8] ^= bpP1[c];
			}
		}
	};

	template<int R>
	static inline void transform(uint64_t* h, const uint64_t* m)
	{
		ct_kupyna_impl<R>::transform(h, m);
	}

	template<int R>
	static inline void outputTransform(uint64_t* h)
	{
		ct_kupyna_impl<R>::outputTransform(h);
	}
#else
	template<int R>
	static inline void G(uint64_t* x, uint64_t* y)
	{
	   for (int c = 0; c != R; ++c)
		   y[c] = kupyna_constants<void>::T[0][static_cast<unsigned char>(x[(c + R) % R])]
			   ^ kupyna_constants<void>::T[1][static_cast<unsigned char>(x[(c + R - 1) % R] >> 8)]
			   ^ kupyna_constants<void>::T[2][static_cast<unsigned char>(x[(c + R - 2) % R] >> 16)]
			   ^ kupyna_constants<void>::T[3][static_cast<unsigned char>(x[(c + R - 3) % R] >> 24)]
			   ^ kupyna_constants<void>::T[4][static_cast<unsigned char>(x[(c + R - 4) % R] >> 32)]
			   ^ kupyna_constants<void>::T[5][static_cast<unsigned char>(x[(c + R - 5) % R] >> 40)]
			   ^ kupyna_constants<void>::T[6][static_cast<unsigned char>(x[(c + R - 6) % R] >> 48)]
			   ^ kupyna_constants<void>::T[7][static_cast<unsigned char>(x[(c + R - (R == 16 ? 11 : 7)) % R] >> 56)];
	}

	template<int R>
	static inline void roundP(uint64_t* x, uint64_t* y, uint64_t i)
	{
	   for (int idx = 0; idx < R; idx++)
		   x[idx] ^= (static_cast<uint64_t>(idx) << 4) ^ i;

	   G<R>(x, y);
	}

	template<int R>
	static inline void roundQ(uint64_t* x, uint64_t* y, uint64_t i)
	{
		for (int j = 0; j < R; ++j)
			x[j] += (0x00F0F0F0F0F0F0F3ULL
					^ ((static_cast<uint64_t>(((R - 1 - j) * 0x10) ^ static_cast<unsigned char>(i))) << 56));

	   G<R>(x, y);
	}

	template<int R>
	static inline void transform(uint64_t* h, const uint64_t* m)
	{
		uint64_t AQ1[R], AQ2[R], AP1[R], AP2[R];

		for (int column = 0; column < R; column++)
		{
			AP1[column] = h[column] ^ m[column];
			AQ1[column] = m[column];
		}

		for (uint64_t r = 0; r < (R == 16 ? 14 : 10); r += 2)
		{
			roundP<R>(AP1, AP2, r);
			roundP<R>(AP2, AP1, r + 1);
			roundQ<R>(AQ1, AQ2, r);
			roundQ<R>(AQ2, AQ1, r + 1);
		}

		for (int column = 0; column < R; column++)
		{
			h[column] = AP1[column] ^ AQ1[column] ^ h[column];
		}
	}

	template<int R>
	static inline void outputTransform(uint64_t* h)
	{
		uint64_t t1[R];
		uint64_t t2[R];

		for (int column = 0; column < R; column++) {
			t1[column] = h[column];
		}

		for (uint64_t r = 0; r < (R == 16 ? 14 : 10); r += 2) {
			roundP<R>(t1, t2, r);
			roundP<R>(t2, t1, r+1);
		}

		for (int column = 0; column < R; column++) {
			h[column] ^= t1[column];
		}
	}
#endif

}

template<size_t HS = 0>
class kupyna_provider
{
public:
	static const bool is_xof = false;

	template<size_t hss=HS, typename std::enable_if<hss == 0>::type* = nullptr>
	kupyna_provider(size_t hashsize)
		: hs(hashsize)
	{
		validate_hash_size(hashsize, { 256, 512 });
	}

	template<size_t hss=HS, typename std::enable_if<hss != 0>::type* = nullptr>
	kupyna_provider()
		: hs(hss)
	{
		static_assert(hss == 256 || hss == 512, "invalid hash size");
	}

	~kupyna_provider()
	{
		clear();
	}

	inline void init()
	{
		pos = 0;
		total = 0;
		memset(&h[0], 0, sizeof(uint64_t)*16);
		h[0] = block_bytes(); // state in bytes
	}

	inline void update(const unsigned char* data, size_t len)
	{
		detail::absorb_bytes(data, len, block_bytes(), block_bytes(), m.data(), pos, total,
			[this](const unsigned char* data, size_t len) { transform(data, len); });
	}

	inline void final(unsigned char* hash)
	{
		total += pos * 8;
		m[pos++] = 0x80;
		size_t limit = block_bytes();
		if (pos > limit - 12)
		{
			if (limit != pos)
				memset(&m[pos], 0, limit - pos);
			transform(m.data(), 1);
			pos = 0;
		}
		memset(&m[pos], 0, limit - pos);
		store_le<uint64_t>(&m[limit - 12], total);
		memset(&m[limit - 4], 0, 4);

		transform(m.data(), 1);
		outputTransform();

		store_le_bytes(hash, h.data(), limit - hash_size() / 8, hash_size() / 8);
	}

	inline void clear()
	{
		zero_memory(h);
		zero_memory(m);
	}

	inline size_t hash_size() const { return hs; }

private:
	inline size_t block_bytes() const { return hs > 256 ? 128 : 64; }

	inline void outputTransform()
	{
		if (hs > 256)
			kupyna_functions::outputTransform<16>(&h[0]);
		else
			kupyna_functions::outputTransform<8>(&h[0]);
	}

	inline void transform(const unsigned char* mp, size_t num_blks)
	{
		for (size_t blk = 0; blk < num_blks; blk++)
		{
			uint64_t M[16];
			load_le_block(M, mp + block_bytes() * blk, hs > 256 ? 16 : 8);
			if (hs > 256)
				kupyna_functions::transform<16>(&h[0], M);
			else
				kupyna_functions::transform<8>(&h[0], M);
		}
	}

	std::array<uint64_t, 16> h;
	std::array<unsigned char, 128> m;
	size_t hs;
	size_t pos;
	uint64_t total;

};

} // namespace detail

} // namespace digestpp

#endif
