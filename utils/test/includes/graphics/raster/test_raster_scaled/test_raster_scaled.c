// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_raster_scaled.c: the cases of a picture at another size (includes/graphics/raster/raster_scaled.c, raster_stretched.c
// and raster_resampled.c). The judge gives each pixel by the definition of its way in fractions, and rounds once at the end.
// A way that blends can be off by the step of its own rounds: 1 of 255, and 2 where it blends twice
#include "graphics/raster/raster.h"
#include "graphics/raster/raster_resampled.h"
#include "utils/test/support/suite.h"

#define COUNT_OF(items) ((unsigned int)(sizeof(items) / sizeof((items)[0])))
#define PIXELS 4096u
#define OUTSIDE 0x12345678u

// a picture drawn from its seed, put over a target of another size, with the most that a channel can be off
typedef struct
{
    unsigned int way;
    unsigned int seed;
    unsigned int width;
    unsigned int height;
    unsigned int to_width;
    unsigned int to_height;
    unsigned int off;
    const Color *want;
} ResampledCase;

// a rectangle of a picture in 16.16, put over a whole target
typedef struct
{
    unsigned int linear;
    unsigned int seed;
    unsigned int width;
    unsigned int height;
    unsigned int to_width;
    unsigned int to_height;
    embed_i32 box[4];
    unsigned int off;
    const Color *want;
} StretchedCase;

static const Color s_pixels_0[] = {
    0xffd02750u, 0xffcb2384u, 0xffad32bdu, 0xff4886aau, 0xff578cadu, 0xffb755c7u, 0xffbe5bfcu, 0xb9763fb9u, 0x00000000u,
    0x7e443c00u, 0xffa5841bu, 0xffcd2683u, 0xeeb92c7au, 0xdd92467au, 0xf95792a9u, 0xf25f90abu, 0xd6995596u, 0xfdb14de1u,
    0xd6993dc9u, 0x51512030u, 0x84624316u, 0xca7c671fu, 0xffc229d8u, 0xcb97426cu, 0x99676c10u, 0xed6fa4a9u, 0xda6a98acu,
    0x88625b47u, 0xd4933eacu, 0xffcc42d1u, 0xf4f4647fu, 0x93915346u, 0x45353e26u, 0xff8755e1u, 0xd07e7190u, 0xa372974eu,
    0xed6ba9c9u, 0xe94ea5d0u, 0xb12d937bu, 0xe0538c78u, 0xff908096u, 0xffcb6ec1u, 0xcb7b7b6bu, 0x862a8619u, 0xff4483bbu,
    0xe76f95b0u, 0xcf95a8aeu, 0xf3629ad9u, 0xff2ea3e5u, 0xff0bc2c9u, 0xff16e957u, 0xff38ca57u, 0xff6661e1u, 0xff509c80u,
    0xff33e312u, 0xff377070u, 0xf67c5b63u, 0xeebc4658u, 0xfa795464u, 0xff436276u, 0xff257985u, 0xff21d47du, 0xf141d281u,
    0xc97b5b95u, 0xdf506c70u, 0xf91e924du, 0xff385930u, 0xff783c1bu, 0xffba1a07u, 0xff99221au, 0xff732237u, 0xff542d60u,
    0xff41a5b5u, 0xeb5ecab5u, 0xafa4724cu, 0xad594652u, 0xb90a306bu, 0xff3a6221u, 0xff408d17u, 0xff5da621u, 0xffb93b73u,
    0xffc307abu, 0xff881bc8u, 0xff617eecu, 0xfd74c6c4u, 0xeac0cc49u, 0x87616129u, 0x39020328u, 0xff3b681du, 0xff1fc01au,
    0xff26fc35u, 0xffcb4dacu, 0xffef00f4u, 0xffa515ffu, 0xff7269ffu, 0xff80c3cau, 0xffceff4cu, 0x74667313u, 0x00000000u,
};

static const Color s_pixels_1[] = {
    0xffcdc4b2u, 0xf576d418u, 0xffb8be85u, 0xf9559d9au, 0xff317b9fu, 0xcc5c5376u,
};

static const Color s_pixels_2[] = {
    0xff7ad71cu, 0xff7ad71cu, 0xff7ad71cu, 0xff7ad71cu, 0xff7ad71cu, 0xff7ad71cu,
};

static const Color s_pixels_3[] = {
    0xff215a62u, 0xff3cef29u, 0xff8c6d01u, 0xff867f59u, 0xbc494b0fu, 0x28152004u, 0x5a141511u, 0xff6c4790u, 0x402a2825u,
    0xff2951cau, 0x5119413au, 0xff9f2867u, 0xa3556469u, 0xaa85365du, 0xffd425fcu, 0xba094a9bu, 0xe6871581u, 0xff96fb18u,
    0xff1329a1u, 0xffa9c757u, 0xff1e747eu, 0xff2955b8u, 0xffe2635eu, 0xffc6cc61u, 0xffba8418u, 0x7f10130cu, 0xff05a6fcu,
    0xffb238a0u, 0xffa68c2eu, 0xffda6e67u, 0xaf9f1540u, 0xff8ff370u,
};

static const Color s_pixels_4[] = {
    0xa92d8077u, 0xad347d78u, 0xb543767cu, 0xcc5d7695u, 0xf2837ec2u, 0xff9481d7u, 0xff319376u, 0xf12d706bu, 0xb0242452u,
    0xae223b56u, 0xea27b477u, 0xff29eb87u, 0xe1723c8du, 0xe9a03ea6u, 0xf9f942dcu, 0xffff62e5u, 0xff9d9ec0u, 0xff6db9aeu,
    0xff55e39bu, 0xff57bd95u, 0xff5b6b88u, 0xe7654d7au, 0xa1756469u, 0x817c6f61u,
};

static const Color s_pixels_5[] = {
    0xffffb86eu, 0xffdd7446u, 0xf7873023u, 0x900c644eu, 0x9e16506bu, 0xff7a1772u, 0xff7d8c68u, 0xdf57a352u, 0x7f172835u,
    0xa00d1c51u, 0xd1122a6eu, 0xbebd7746u, 0xe2ae583du, 0xfc8e3c3au, 0xb7586159u, 0xc04e4661u, 0xff660f57u, 0xff707e64u,
    0xf05e975fu, 0xab312745u, 0xc0401576u, 0xe0551ca4u, 0x413d0f0eu, 0x9c622b37u, 0xff994f69u, 0xfcd16072u, 0xfaa53954u,
    0xff3f0229u, 0xff556257u, 0xff667d72u, 0xf75a2667u, 0xf89711b8u, 0xfccd10fcu, 0x82794b6eu, 0xbd82418au, 0xff8c41adu,
    0xff937ac0u, 0xff635a83u, 0xd819061cu, 0xa62d2f21u, 0xb0384655u, 0xff2d2fa7u, 0xffa44ee2u, 0xffff6cffu, 0xffecbcefu,
    0xffc26eebu, 0xff7a29e9u, 0xff238dffu, 0xe3007eaeu, 0x9d031621u, 0x440a0200u, 0x5b051538u, 0xf30047d3u, 0xff8f95e4u,
    0xffffccd1u, 0xffecd8e4u, 0xffc383f4u, 0xff8228f0u, 0xba3f4e9du, 0x85245257u, 0x6c273332u, 0x830a1251u, 0xbc1a2d70u,
    0xff618a7bu, 0xc3778672u, 0x7a7a6f67u, 0xffc1c4abu, 0xffaa84c5u, 0xf08735c7u, 0x8e652a51u, 0x58563b25u, 0x60525548u,
    0xd12a30a7u, 0xff4846aau, 0xffb4a436u, 0x91717124u, 0x3622332du, 0xff747357u, 0xe37a6450u, 0xbf795755u, 0xcc5c6d8du,
    0xb9597b88u, 0x9a6b7961u, 0xe7784bb0u, 0xfb8637bcu, 0xb8965064u, 0xb598826au, 0xbe96a780u, 0xff494429u, 0xcf5e500du,
    0xa3716a14u, 0xf45597b6u, 0xf557a3c6u, 0xbe778c6fu, 0xefa459afu, 0xe6a92cc2u, 0x8f7f1c84u, 0xcdb08c98u, 0xffe1efb6u,
};

static const Color s_pixels_6[] = {
    0xca6c825cu, 0xcd755f4bu, 0xe3627989u, 0xee696c61u, 0xf86f7c85u, 0xd0396a4bu,
};

static const Color s_pixels_7[] = {
    0x150c0e0bu, 0x150c0e0bu, 0x150c0e0bu, 0x150c0e0bu, 0x150c0e0bu, 0x150c0e0bu,
};

static const Color s_pixels_8[] = {
    0xff94a1aau, 0xff36bf67u, 0xffaa89b8u, 0xb03d5648u, 0xac79654au, 0xffa77cadu, 0xc1598270u, 0xea5a6eadu, 0xff8ad944u,
    0xed5e625du, 0xd27e763eu, 0xf2c57598u, 0xff80868cu, 0xe089ca56u, 0x99517d37u, 0xff8a909du, 0xc96a6994u, 0xe085767eu,
    0xffbd7050u, 0xff8f5da9u, 0xff859b6au, 0xc37b937bu, 0xffb29e7cu, 0xf354736cu, 0xff6a6f9eu, 0xff7ba4a3u, 0xaf6e65a1u,
    0xe46f96cau, 0xe9396249u, 0xc76c2783u, 0xb2a66883u, 0xef4f8337u,
};

static const Color s_pixels_9[] = {
    0x93226575u, 0xb0406589u, 0xef8367b6u, 0xf98d6eb2u, 0xd05e7d7eu, 0xbc498366u, 0xfe2b6cbdu, 0xff5176a4u, 0xffa38d6eu,
    0xffc49755u, 0xffb39758u, 0xffab965au, 0xff7dd12fu, 0xe76ab726u, 0xa1407e14u, 0x792c5d22u, 0x6e2e5552u, 0x692e5167u,
    0xffc91459u, 0xf2921c64u, 0xcd1c2d7cu, 0xd0254b7cu, 0xfcae7762u, 0xffee8b56u,
};

static const Color s_pixels_10[] = {
    0x01000000u, 0x746c1401u, 0xffea3e15u, 0xffd3bf9du, 0xffd0f2a8u, 0xffdbe857u, 0x86685f3fu, 0x4b2e1134u, 0x623f133bu,
    0xb93f5f37u, 0xff3e9f33u, 0x56331839u, 0x95782034u, 0xe4cb3b3cu, 0xf3c7b5a3u, 0xfbc9e3a9u, 0xffd0d666u, 0xae617163u,
    0x8727335du, 0x96322755u, 0xd0595b61u, 0xff78876du, 0xe3894198u, 0xcc8e3588u, 0xb697377cu, 0xdeb4a5adu, 0xf5bfcaaau,
    0xffbdb980u, 0xf255919fu, 0xeb1a6ba2u, 0xee1c4a80u, 0xf78354a8u, 0xffd960cdu, 0xcf874b9fu, 0xce9655a3u, 0xd1a768a5u,
    0xeba79f92u, 0xf993bf8du, 0xff6fd091u, 0xff66a2b0u, 0xff5e76a5u, 0xff564d62u, 0xff727895u, 0xff8ba1c7u, 0x92704d91u,
    0xc49b76b0u, 0xffc8a6c9u, 0xff9d9c6du, 0xff5fb967u, 0xff13f4a1u, 0xff7fafb7u, 0xffb57598u, 0xffa34833u, 0xff52a86cu,
    0xff11fda8u, 0xcf418d9au, 0xe5807caeu, 0xffc56cc1u, 0xff94909cu, 0xff6c8e76u, 0xff4b6e50u, 0xffa08388u, 0xffc88e82u,
    0xffb48d28u, 0xff7c835cu, 0xff517a91u, 0xff23b894u, 0xff6d7b9du, 0xffc03baau, 0xff8c7bb8u, 0xf9746480u, 0xee720b14u,
    0xf9ab5f6au, 0xffc69f7bu, 0xffb6c430u, 0xff9d735cu, 0xff892c89u, 0xff488d4du, 0xff796250u, 0xffad305au, 0xff823c8bu,
    0xd9673e76u, 0x9659382cu, 0xd964628fu, 0xff7190b2u, 0xff80c680u, 0xff95bd9du, 0xffa5afbcu, 0xff5f7422u, 0xff805321u,
    0xffa2292au, 0xff7b1770u, 0xc65f2870u, 0x624a533bu, 0xc63963a6u, 0xff3d87d3u, 0xff5fc7afu, 0xff90e9c5u, 0xffb5fddbu,
};

static const Color s_pixels_11[] = {
    0xff619b61u, 0xec5b52a4u, 0xa1536d21u, 0xc0996d90u, 0xff553e67u, 0xcf498f89u,
};

static const Color s_pixels_12[] = {
    0xff29de77u, 0xff29de77u, 0xff29de77u, 0xff29de77u, 0xff29de77u, 0xff29de77u,
};

static const Color s_pixels_13[] = {
    0xffac74d7u, 0xf7b1cd40u, 0xf587c3a4u, 0xff799c74u, 0x8d6b3e61u, 0xeec02079u, 0xff34315fu, 0xffa24c2fu, 0xffa782aeu,
    0xffce0274u, 0xff8f6e60u, 0xb17d4a94u, 0xff307355u, 0xff0c7221u, 0xff630abfu, 0xc8a2774fu, 0xff86a37eu, 0xe8df2f49u,
    0xff61d93eu, 0xbc718428u, 0xff92677bu, 0xff22b2bfu, 0xffc9b7dfu, 0xa46b826du, 0xff607724u, 0xf042c5d4u, 0xff1e3189u,
    0xff6078acu, 0xff55734du, 0x3f1c3526u, 0xffd1dedbu, 0x764c2724u,
};

static const Color s_pixels_14[] = {
    0xffe3bebeu, 0xffc8aea8u, 0xff928f7bu, 0xfb8f836fu, 0xf4be8a84u, 0xf0d58e8eu, 0xf88188b2u, 0xfa847b9fu, 0xfd8a6179u,
    0xff904d58u, 0xff96413au, 0xff993b2bu, 0xff857cb4u, 0xe468778eu, 0xad2f6f43u, 0xa6315e3au, 0xcf6c4573u, 0xe38a388fu,
    0xba37982fu, 0xcb50903cu, 0xee838156u, 0xff976f70u, 0xff8c5a89u, 0xff865096u,
};

static const Color s_pixels_15[] = {
    0xffa9487fu, 0xffa9487fu, 0x8268544bu, 0xff72baf0u, 0xff72baf0u, 0xff908636u, 0xff3aca7eu, 0xff3aca7eu, 0xffbeaebau,
    0x120e0205u, 0x120e0205u, 0xffa9487fu, 0xffa9487fu, 0x8268544bu, 0xff72baf0u, 0xff72baf0u, 0xff908636u, 0xff3aca7eu,
    0xff3aca7eu, 0xffbeaebau, 0x120e0205u, 0x120e0205u, 0xff659716u, 0xff659716u, 0xffc8ecc0u, 0xff4e15c2u, 0xff4e15c2u,
    0xffa2d4fbu, 0xff1daf83u, 0xff1daf83u, 0xffd658c9u, 0xffbedf80u, 0xffbedf80u, 0xff659716u, 0xff659716u, 0xffc8ecc0u,
    0xff4e15c2u, 0xff4e15c2u, 0xffa2d4fbu, 0xff1daf83u, 0xff1daf83u, 0xffd658c9u, 0xffbedf80u, 0xffbedf80u, 0xffd343dfu,
    0xffd343dfu, 0xffe9bdfdu, 0xff49fbe0u, 0xff49fbe0u, 0x66663b5cu, 0xffb8d42bu, 0xffb8d42bu, 0xffe252f9u, 0xfffce117u,
    0xfffce117u, 0x0c060407u, 0x0c060407u, 0xff07d35cu, 0xffff9093u, 0xffff9093u, 0xff428088u, 0xff77654au, 0xff77654au,
    0xff05ad9fu, 0xff4a59feu, 0xff4a59feu, 0x0c060407u, 0x0c060407u, 0xff07d35cu, 0xffff9093u, 0xffff9093u, 0xff428088u,
    0xff77654au, 0xff77654au, 0xff05ad9fu, 0xff4a59feu, 0xff4a59feu, 0xff185158u, 0xff185158u, 0xff49f5dbu, 0xffb44805u,
    0xffb44805u, 0xff51e3b5u, 0xff647180u, 0xff647180u, 0xffe50605u, 0xff443c1du, 0xff443c1du, 0xff185158u, 0xff185158u,
    0xff49f5dbu, 0xffb44805u, 0xffb44805u, 0xff51e3b5u, 0xff647180u, 0xff647180u, 0xffe50605u, 0xff443c1du, 0xff443c1du,
};

static const Color s_pixels_16[] = {
    0xffe8fc09u, 0xff85fc14u, 0xff960956u, 0xff6e22b0u, 0xff772d12u, 0xffef043au,
};

static const Color s_pixels_17[] = {
    0x9360922bu, 0x9360922bu, 0x9360922bu, 0x9360922bu, 0x9360922bu, 0x9360922bu,
};

static const Color s_pixels_18[] = {
    0xff605c54u, 0xffac6a76u, 0x6d2a1f1au, 0xff2a8cd3u, 0x990c1e4cu, 0x421f2701u, 0xffa7fe42u, 0xffdcec6au, 0xff7d9ce7u,
    0xff29672fu, 0x7211373fu, 0xffc72755u, 0xd50aa7a4u, 0xffb764a4u, 0xffe4e347u, 0xff41a675u, 0x23001203u, 0x8f713f22u,
    0x98893e5du, 0xff8b8039u, 0xff86bf29u, 0xff924b39u, 0xffb1d89du, 0xffcc41fbu, 0xffdb6b18u, 0xff90a297u, 0xff6c0142u,
    0xff33bf4au, 0xee8d5798u, 0xffd43541u, 0xffcff272u, 0xff3cd2c2u,
};

static const Color s_pixels_19[] = {
    0xff2ec0d1u, 0xff2ec0d1u, 0x7a6d3246u, 0x7a6d3246u, 0xff5c184bu, 0xff5c184bu, 0xff6b3546u, 0xff6b3546u, 0xff760a00u,
    0xff760a00u, 0x894a202cu, 0x894a202cu, 0x26172223u, 0x26172223u, 0xffcbd4b4u, 0xffcbd4b4u, 0xff82e397u, 0xff82e397u,
    0x96854e2du, 0x96854e2du, 0xff943df7u, 0xff943df7u, 0xff668596u, 0xff668596u,
};

static const Color s_pixels_20[] = {
    0xff726f8fu, 0x9f6a470eu, 0x9f6a470eu, 0x9f6a470eu, 0xffcbf06au, 0xffcbf06au, 0x90560a85u, 0x90560a85u, 0xff9bfa59u,
    0x552e144fu, 0x552e144fu, 0x552e144fu, 0xf32dd546u, 0xf32dd546u, 0xffbf048au, 0xffbf048au, 0xff9bfa59u, 0x552e144fu,
    0x552e144fu, 0x552e144fu, 0xf32dd546u, 0xf32dd546u, 0xffbf048au, 0xffbf048au, 0xff9bfa59u, 0x552e144fu, 0x552e144fu,
    0x552e144fu, 0xf32dd546u, 0xf32dd546u, 0xffbf048au, 0xffbf048au, 0xff5489eau, 0x08070206u, 0x08070206u, 0x08070206u,
    0x06010205u, 0x06010205u, 0x1e0f0619u, 0x1e0f0619u, 0xff5489eau, 0x08070206u, 0x08070206u, 0x08070206u, 0x06010205u,
    0x06010205u, 0x1e0f0619u, 0x1e0f0619u,
};

static const Color s_pixels_21[] = {
    0xfff0d1a1u, 0xfff0d1a1u, 0xffc0f521u, 0xffd521c0u, 0xbb235c5du, 0x703c2734u, 0x8e747369u, 0x8e747369u, 0xff1b8e84u,
    0xff1b8e84u, 0xff0ad2c5u, 0xff50bcfdu, 0xff37e9d1u, 0x7330073du, 0xff6e8968u, 0xff6e8968u, 0xff5fd8dcu, 0xff5fd8dcu,
    0xd403be39u, 0xff39ec3au, 0xff4c918du, 0xebe6db7au, 0xfd0bd201u, 0xfd0bd201u, 0xff5fd8dcu, 0xff5fd8dcu, 0xd403be39u,
    0xff39ec3au, 0xff4c918du, 0xebe6db7au, 0xfd0bd201u, 0xfd0bd201u, 0xff280077u, 0xff280077u, 0xfff13f24u, 0xffd2a1d0u,
    0xffff4bdau, 0x06010501u, 0x885a1d0cu, 0x885a1d0cu, 0xff280077u, 0xff280077u, 0xfff13f24u, 0xffd2a1d0u, 0xffff4bdau,
    0x06010501u, 0x885a1d0cu, 0x885a1d0cu,
};

static const Color s_pixels_22[] = {
    0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u,
    0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u,
    0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u,
    0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u,
    0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u,
    0xdfc83e01u, 0xdfc83e01u, 0xdfc83e01u,
};

static const Color s_pixels_23[] = {
    0xff292dc9u, 0xff292dc9u, 0xff3a2527u, 0xff3a2527u, 0x08050707u, 0x08050707u, 0xff1ab033u, 0xff1ab033u, 0xff292dc9u,
    0xff292dc9u, 0xff3a2527u, 0xff3a2527u, 0x08050707u, 0x08050707u, 0xff1ab033u, 0xff1ab033u, 0x5543273eu, 0x5543273eu,
    0xff9b1ef3u, 0xff9b1ef3u, 0x7e0d6508u, 0x7e0d6508u, 0xee2fe845u, 0xee2fe845u, 0x5543273eu, 0x5543273eu, 0xff9b1ef3u,
    0xff9b1ef3u, 0x7e0d6508u, 0x7e0d6508u, 0xee2fe845u, 0xee2fe845u, 0xff95e3d7u, 0xff95e3d7u, 0xffb16ff1u, 0xffb16ff1u,
    0x95424a4au, 0x95424a4au, 0xff9755a9u, 0xff9755a9u, 0xff95e3d7u, 0xff95e3d7u, 0xffb16ff1u, 0xffb16ff1u, 0x95424a4au,
    0x95424a4au, 0xff9755a9u, 0xff9755a9u,
};

static const Color s_pixels_24[] = {
    0xf3a99c7fu, 0xda79567fu, 0xc44a147eu, 0xd9462f54u, 0xed424a29u, 0xef3e6223u, 0xe23b7938u, 0xcf378948u, 0xf973548eu,
    0xee6a4698u, 0xe36238a0u, 0xe3714c67u, 0xe47f5f2fu, 0xe6826c1du, 0xe97d7528u, 0xe4747930u, 0xff461a9bu, 0xff6138aau,
    0xfe7d57b7u, 0xee986578u, 0xdeb37338u, 0xdfbb751eu, 0xecb5701eu, 0xf1a7691eu, 0xff6e5594u, 0xff8f4680u, 0xffae396cu,
    0xf5a0566au, 0xec927469u, 0xdd8b765eu, 0xca8a644cu, 0xb885533cu, 0xff97918eu, 0xffbc5455u, 0xffdf1c21u, 0xfda8485du,
    0xfb717599u, 0xdc5c769eu, 0xa7605879u, 0x7e633d59u, 0xffa38b91u, 0xffc35952u, 0xffe02a18u, 0xffae4359u, 0xff7d5b99u,
    0xdf665c9eu, 0xa8614d76u, 0x7c5d3e52u,
};

static const Color s_pixels_25[] = {
    0xfff8086du, 0xebcc1072u, 0xb7554865u, 0xd4af541cu, 0xd4553f85u, 0xffbbaa5eu, 0xb68a8044u, 0xa5736d4cu, 0xff7c312fu,
    0xf76b2c38u, 0xe053214fu, 0xf3bf5d63u, 0xf35fafa3u, 0xff358477u, 0xeba62d63u, 0xe7bd2062u, 0xea3b1e64u, 0xec362370u,
    0xf736469bu, 0xe77f6795u, 0xa3577769u, 0xb00c6062u, 0xf49173abu, 0xffb17ab8u, 0xea6f5d88u, 0xee626296u, 0xe12772b8u,
    0xb14f6c74u, 0xa379655bu, 0xb0434274u, 0xc1567a9eu, 0xc15f89a3u, 0xffd0d672u, 0xffb3cd82u, 0xb72c7b8cu, 0x7e4e6930u,
    0xffb7a78au, 0xff8d30aau, 0x8625254fu, 0x6a142c3bu, 0xffd0d672u, 0xffb3cd82u, 0xb72c7b8cu, 0x7e4e6930u, 0xffb7a78au,
    0xff8d30aau, 0x8625254fu, 0x6a142c3bu,
};

static const Color s_pixels_26[] = {
    0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u,
    0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u,
    0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u,
    0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u,
    0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u, 0xffc71318u,
    0xffc71318u, 0xffc71318u, 0xffc71318u,
};

static const Color s_pixels_27[] = {
    0xcb93766fu, 0xd080a77au, 0xe566d1aeu, 0xf464bbc2u, 0xfb7966b6u, 0xff74529du, 0xff577f75u, 0xff48827fu, 0xff9b7e98u,
    0xff8fa2a6u, 0xff79b5c3u, 0xff7b98ceu, 0xff934ac7u, 0xf77d37a2u, 0xe6375d60u, 0xe62f655cu, 0xff5155aau, 0xff604ec5u,
    0xff6c4eaau, 0xff784ba4u, 0xff8645b3u, 0xe6724796u, 0xb43c504fu, 0xb44a6534u, 0xff3b48a4u, 0xff5030b7u, 0xff702981u,
    0xff7e3371u, 0xff7c4c87u, 0xde675679u, 0x9b405146u, 0x9b4f6329u, 0xff585685u, 0xff5f487cu, 0xff854848u, 0xff8c4f35u,
    0xff745f44u, 0xde5c644au, 0x9d425f45u, 0x9d3d603bu, 0xf05e627au, 0xf05e6664u, 0xfa777345u, 0xff7d7831u, 0xff707628u,
    0xe75f7539u, 0xb64a7363u, 0xb63c696du,
};

static const ResampledCase s_resampled[] = {
    {RASTER_RESAMPLED_BICUBIC, 715393165u, 7u, 5u, 11u, 9u, 1u, s_pixels_0},
    {RASTER_RESAMPLED_BICUBIC, 84670905u, 7u, 5u, 3u, 2u, 1u, s_pixels_1},
    {RASTER_RESAMPLED_BICUBIC, 872369256u, 1u, 1u, 3u, 2u, 1u, s_pixels_2},
    {RASTER_RESAMPLED_BICUBIC, 949622852u, 9u, 8u, 4u, 8u, 1u, s_pixels_3},
    {RASTER_RESAMPLED_BICUBIC, 1045342878u, 3u, 8u, 6u, 4u, 1u, s_pixels_4},
    {RASTER_RESAMPLED_AUTO, 1005366063u, 7u, 5u, 11u, 9u, 1u, s_pixels_5},
    {RASTER_RESAMPLED_AUTO, 805315293u, 7u, 5u, 3u, 2u, 1u, s_pixels_6},
    {RASTER_RESAMPLED_AUTO, 707275518u, 1u, 1u, 3u, 2u, 1u, s_pixels_7},
    {RASTER_RESAMPLED_AUTO, 636849158u, 9u, 8u, 4u, 8u, 1u, s_pixels_8},
    {RASTER_RESAMPLED_AUTO, 336928281u, 3u, 8u, 6u, 4u, 1u, s_pixels_9},
    {RASTER_RESAMPLED_BILINEAR, 451453726u, 7u, 5u, 11u, 9u, 2u, s_pixels_10},
    {RASTER_RESAMPLED_BILINEAR, 216388193u, 7u, 5u, 3u, 2u, 2u, s_pixels_11},
    {RASTER_RESAMPLED_BILINEAR, 916276169u, 1u, 1u, 3u, 2u, 2u, s_pixels_12},
    {RASTER_RESAMPLED_BILINEAR, 136545222u, 9u, 8u, 4u, 8u, 2u, s_pixels_13},
    {RASTER_RESAMPLED_BILINEAR, 98052061u, 3u, 8u, 6u, 4u, 2u, s_pixels_14},
    {RASTER_RESAMPLED_NEAREST, 648086752u, 7u, 5u, 11u, 9u, 0u, s_pixels_15},
    {RASTER_RESAMPLED_NEAREST, 366781927u, 7u, 5u, 3u, 2u, 0u, s_pixels_16},
    {RASTER_RESAMPLED_NEAREST, 904876034u, 1u, 1u, 3u, 2u, 0u, s_pixels_17},
    {RASTER_RESAMPLED_NEAREST, 988719429u, 9u, 8u, 4u, 8u, 0u, s_pixels_18},
    {RASTER_RESAMPLED_NEAREST, 262948610u, 3u, 8u, 6u, 4u, 0u, s_pixels_19},
};

static const StretchedCase s_stretched[] = {
    {0u, 914821059u, 7u, 6u, 8u, 6u, {98304, 32768, 212992, 163840}, 0u, s_pixels_20},
    {0u, 289783311u, 7u, 6u, 8u, 6u, {-65536, 131072, 589824, 327680}, 0u, s_pixels_21},
    {0u, 52279000u, 7u, 6u, 8u, 6u, {0, 0, 16384, 16384}, 0u, s_pixels_22},
    {0u, 845605561u, 7u, 6u, 8u, 6u, {65536, 65536, 262144, 196608}, 0u, s_pixels_23},
    {1u, 308999737u, 7u, 6u, 8u, 6u, {98304, 32768, 212992, 163840}, 2u, s_pixels_24},
    {1u, 296306124u, 7u, 6u, 8u, 6u, {-65536, 131072, 589824, 327680}, 2u, s_pixels_25},
    {1u, 777841765u, 7u, 6u, 8u, 6u, {0, 0, 16384, 16384}, 2u, s_pixels_26},
    {1u, 316929252u, 7u, 6u, 8u, 6u, {65536, 65536, 262144, 196608}, 2u, s_pixels_27},
};

static Color s_from[PIXELS];
static Color s_to[PIXELS];
static Raster s_source;
static Raster s_target;

// the source of `width` by `height` drawn from `seed`, each color with its alpha in it, as the judge draws it
static void source_drawn(unsigned int seed, unsigned int width, unsigned int height)
{
    TEST_ASSERT_TRUE((width * height) <= PIXELS);
    s_source = (Raster){.width = width, .height = height, .pixels = s_from};
    // Explicit cast widens the seed, whose product fills the state
    unsigned long long state = ((unsigned long long)seed * 0x9E3779B97F4A7C15ULL) + 1ULL;
    for (unsigned int at = 0u; at < (width * height); at += 1u)
    {
        state ^= state << 13u;
        state ^= state >> 7u;
        state ^= state << 17u;
        const unsigned long long bits = state >> 16u;
        // each part of the bits is a byte
        const unsigned int alpha = ((bits & 3ULL) != 0ULL) ? 255u : (unsigned int)((bits >> 2u) & 255ULL);
        Color color = alpha << 24u;
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            const unsigned int value = (unsigned int)((bits >> (10u + (8u * channel))) & 255ULL);
            color |= ((value * alpha) / 255u) << (8u * channel);
        }
        s_from[at] = color;
    }
}

static void target_made(unsigned int width, unsigned int height)
{
    TEST_ASSERT_TRUE((width * height) <= PIXELS);
    s_target = (Raster){.width = width, .height = height, .pixels = s_to};
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_to[at] = OUTSIDE;
    }
}

// each channel of the target within `off` of what the judge gives
static void target_is(const Color *want, unsigned int off)
{
    for (unsigned int at = 0u; at < (s_target.width * s_target.height); at += 1u)
    {
        for (unsigned int channel = 0u; channel < 32u; channel += 8u)
        {
            TEST_ASSERT_UINT_WITHIN(off, (want[at] >> channel) & 255u, (s_to[at] >> channel) & 255u);
        }
    }
}

static unsigned int stretched(const embed_i32 *box, Rect place, unsigned int linear, const Rect *part)
{
    return EMBED_CALL(raster_stretched, RasterStretchedCfg, .target = &s_target, .source = &s_source, .from_x = box[0],
                      .from_y = box[1], .from_width = box[2], .from_height = box[3], .place = place, .linear = linear,
                      .part = part);
}

void setUp(void)
{
}

void tearDown(void)
{
}

void test_each_way_gives_the_pixels_of_its_definition(void)
{
    for (unsigned int each = 0u; each < COUNT_OF(s_resampled); each += 1u)
    {
        const ResampledCase *const item = &s_resampled[each];
        source_drawn(item->seed, item->width, item->height);
        target_made(item->to_width, item->to_height);
        TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(raster_resampled, RasterResampledCfg, .target = &s_target,
                                              .source = &s_source, .way = item->way));
        target_is(item->want, item->off);
        TEST_ASSERT_EQUAL_HEX32(OUTSIDE, s_to[item->to_width * item->to_height]);
    }
}

void test_a_way_with_no_picture_changes_nothing(void)
{
    for (unsigned int way = RASTER_RESAMPLED_AUTO; way <= (RASTER_RESAMPLED_BICUBIC + 1u); way += 1u)
    {
        // no pixels in the source, none in the target, a side of 0 and one past the largest
        for (unsigned int wrong = 0u; wrong < 4u; wrong += 1u)
        {
            source_drawn(5u, 4u, 4u);
            target_made(3u, 3u);
            s_source.pixels = (wrong == 0u) ? EMBED_NULL : s_from;
            s_target.pixels = (wrong == 1u) ? EMBED_NULL : s_to;
            s_source.width = (wrong == 2u) ? 0u : 4u;
            s_target.height = (wrong == 3u) ? 32768u : 3u;
            TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(raster_resampled, RasterResampledCfg, .target = &s_target,
                                                  .source = &s_source, .way = way));
            TEST_ASSERT_EQUAL_HEX32(OUTSIDE, s_to[0]);
        }
    }
    source_drawn(5u, 4u, 4u);
    target_made(3u, 3u);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(raster_resampled, RasterResampledCfg, .target = &s_target, .source = &s_source,
                                          .way = RASTER_RESAMPLED_BICUBIC + 1u));
}

void test_a_rectangle_at_any_size_gives_the_pixels_of_its_definition(void)
{
    for (unsigned int each = 0u; each < COUNT_OF(s_stretched); each += 1u)
    {
        const StretchedCase *const item = &s_stretched[each];
        source_drawn(item->seed, item->width, item->height);
        target_made(item->to_width, item->to_height);
        const Rect whole = {0, 0, (int)item->to_width, (int)item->to_height};
        TEST_ASSERT_EQUAL_UINT(1u, stretched(item->box, whole, item->linear, EMBED_NULL));
        target_is(item->want, item->off);
        // a part of the picture has the pixels of the whole one, and nothing outside it changes
        static Color s_whole[PIXELS];
        memor.cpy(&(MemoriaCfg){.dst = s_whole, .src = s_to, .bytes = sizeof(s_whole)});
        target_made(item->to_width, item->to_height);
        const Rect part = {2, 1, 4, 3};
        s_target.clip = (Rect){0, 2, 5, 30};
        TEST_ASSERT_EQUAL_UINT(1u, stretched(item->box, whole, item->linear, &part));
        for (unsigned int at = 0u; at < (item->to_width * item->to_height); at += 1u)
        {
            const unsigned int x = at % item->to_width;
            const unsigned int y = at / item->to_width;
            const int inside = (x >= 2u) && (x < 5u) && (y >= 2u) && (y < 4u);
            TEST_ASSERT_EQUAL_HEX32(inside ? s_whole[at] : OUTSIDE, s_to[at]);
        }
    }
}

void test_a_rectangle_of_the_same_size_goes_over_pixel_for_pixel(void)
{
    source_drawn(77u, 9u, 8u);
    for (unsigned int linear = 0u; linear < 2u; linear += 1u)
    {
        target_made(10u, 10u);
        static const embed_i32 s_box[4] = {2 * 65536, 3 * 65536, 5 * 65536, 4 * 65536};
        TEST_ASSERT_EQUAL_UINT(1u, stretched(s_box, (Rect){1, 2, 5, 4}, linear, EMBED_NULL));
        for (unsigned int at = 0u; at < 100u; at += 1u)
        {
            const unsigned int x = at % 10u;
            const unsigned int y = at / 10u;
            const int inside = (x >= 1u) && (x < 6u) && (y >= 2u) && (y < 6u);
            TEST_ASSERT_EQUAL_HEX32(inside ? s_from[((y + 1u) * 9u) + x + 1u] : OUTSIDE, s_to[at]);
        }
    }
}

void test_a_stretch_that_cannot_be_changes_nothing(void)
{
    source_drawn(7u, 4u, 4u);
    target_made(8u, 8u);
    static const embed_i32 s_box[4] = {0, 0, 65536, 65536};
    static const embed_i32 s_flat[2][4] = {{0, 0, 0, 65536}, {0, 0, 65536, 0}};
    static const Rect s_places[] = {{0, 0, 0, 1}, {0, 0, 1, 0}, {-1, 0, 2, 2}, {0, -1, 2, 2}, {7, 0, 2, 2}, {0, 7, 2, 2}};
    for (unsigned int each = 0u; each < COUNT_OF(s_places); each += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(0u, stretched(s_box, s_places[each], 0u, EMBED_NULL));
    }
    TEST_ASSERT_EQUAL_UINT(0u, stretched(s_flat[0], (Rect){0, 0, 2, 2}, 0u, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, stretched(s_flat[1], (Rect){0, 0, 2, 2}, 0u, EMBED_NULL));
    // a part beside the place is no error, and changes nothing
    const Rect beside = {4, 4, 2, 2};
    TEST_ASSERT_EQUAL_UINT(1u, stretched(s_box, (Rect){0, 0, 2, 2}, 0u, &beside));
    s_source.width = 0u;
    TEST_ASSERT_EQUAL_UINT(0u, stretched(s_box, (Rect){0, 0, 2, 2}, 0u, EMBED_NULL));
    s_source.width = 4u;
    s_source.pixels = EMBED_NULL;
    TEST_ASSERT_EQUAL_UINT(0u, stretched(s_box, (Rect){0, 0, 2, 2}, 0u, EMBED_NULL));
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX32(OUTSIDE, s_to[at]);
    }
}

void test_a_whole_factor_makes_a_square_of_each_pixel(void)
{
    // a target of the same shape, one with bands at its sides, one with bands above and below, and one of the same size
    static const unsigned int s_sizes[][2] = {{12u, 9u}, {17u, 9u}, {13u, 14u}, {4u, 3u}};
    for (unsigned int each = 0u; each < COUNT_OF(s_sizes); each += 1u)
    {
        source_drawn(31u + each, 4u, 3u);
        target_made(s_sizes[each][0], s_sizes[each][1]);
        const unsigned int across = s_sizes[each][0] / 4u;
        const unsigned int down = s_sizes[each][1] / 3u;
        const unsigned int factor = (across < down) ? across : down;
        const unsigned int left = (s_sizes[each][0] - (4u * factor)) / 2u;
        const unsigned int top = (s_sizes[each][1] - (3u * factor)) / 2u;
        Rect written = {0, 0, 0, 0};
        TEST_ASSERT_EQUAL_UINT(factor, EMBED_CALL(raster_scaled, RasterScaledCfg, .target = &s_target, .source = &s_source,
                                                  .clear = 0xFF010203u, .written_out = &written));
        TEST_ASSERT_EQUAL_INT((int)s_sizes[each][0], written.width);
        TEST_ASSERT_EQUAL_INT((int)s_sizes[each][1], written.height);
        for (unsigned int at = 0u; at < (s_sizes[each][0] * s_sizes[each][1]); at += 1u)
        {
            // a place before the band wraps to a large number, and it is then outside
            const unsigned int x = ((at % s_sizes[each][0]) - left) / factor;
            const unsigned int y = ((at / s_sizes[each][0]) - top) / factor;
            TEST_ASSERT_EQUAL_HEX32(((x < 4u) && (y < 3u)) ? s_from[(y * 4u) + x] : 0xFF010203u, s_to[at]);
        }
        // one part changes alone, and what it wrote comes back
        target_made(s_sizes[each][0], s_sizes[each][1]);
        static const Rect s_part = {-3, 1, 5, 9};
        TEST_ASSERT_EQUAL_UINT(factor, EMBED_CALL(raster_scaled, RasterScaledCfg, .target = &s_target, .source = &s_source,
                                                  .clear = 0u, .part = &s_part, .written_out = &written));
        TEST_ASSERT_EQUAL_INT((int)left, written.x);
        TEST_ASSERT_EQUAL_INT((int)(top + factor), written.y);
        TEST_ASSERT_EQUAL_INT((int)(2u * factor), written.width);
        TEST_ASSERT_EQUAL_INT((int)(2u * factor), written.height);
        for (unsigned int at = 0u; at < (s_sizes[each][0] * s_sizes[each][1]); at += 1u)
        {
            const unsigned int x = ((at % s_sizes[each][0]) - left) / factor;
            const unsigned int y = ((at / s_sizes[each][0]) - top) / factor;
            TEST_ASSERT_EQUAL_HEX32(((x < 2u) && (y >= 1u) && (y < 3u)) ? s_from[(y * 4u) + x] : OUTSIDE, s_to[at]);
        }
    }
    // the outputs are the choice of the caller, and a part beside the source writes nothing
    static const Rect s_beside = {4, 0, 2, 2};
    Rect written = {1, 1, 1, 1};
    target_made(12u, 9u);
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(raster_scaled, RasterScaledCfg, .target = &s_target, .source = &s_source,
                                          .part = &s_beside, .written_out = &written));
    TEST_ASSERT_EQUAL_INT(0, written.width);
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(raster_scaled, RasterScaledCfg, .target = &s_target, .source = &s_source,
                                          .part = &s_beside));
    TEST_ASSERT_EQUAL_HEX32(OUTSIDE, s_to[0]);
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(raster_scaled, RasterScaledCfg, .target = &s_target, .source = &s_source));
    // a source larger than the target, and rasters with no pixels
    target_made(3u, 9u);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(raster_scaled, RasterScaledCfg, .target = &s_target, .source = &s_source));
    target_made(9u, 2u);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(raster_scaled, RasterScaledCfg, .target = &s_target, .source = &s_source));
    s_target.pixels = EMBED_NULL;
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(raster_scaled, RasterScaledCfg, .target = &s_target, .source = &s_source));
}
