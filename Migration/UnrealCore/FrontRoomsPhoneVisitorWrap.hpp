#pragma once

#include "FrontRoomsPhoneVisitor.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <string>
#include <utility>

namespace frontrooms::migration::phoneVisitor
{
    namespace detail
    {
        inline constexpr char16_t MiddleDot = u'\u00b7', RightQuote = u'\u2019';
        inline constexpr std::u16string_view MiddleJoin = u" \u00b7 ", MiddleTail = u" \u00b7";

        // BMP runs of the original C# RunChar (Letter or non-decimal Number) and invariant
        // lowercase. Generated from the CLR routines used by the compiled source oracle.
        struct WordRange { int first, last; };
        struct LowerRange { int first, last, stride, offset; };
        inline constexpr WordRange WordRanges[] = {
            {0x0041, 0x005a}, {0x0061, 0x007a}, {0x00aa, 0x00aa}, {0x00b2, 0x00b3},
            {0x00b5, 0x00b5}, {0x00b9, 0x00ba}, {0x00bc, 0x00be}, {0x00c0, 0x00d6},
            {0x00d8, 0x00f6}, {0x00f8, 0x02c1}, {0x02c6, 0x02d1}, {0x02e0, 0x02e4},
            {0x02ec, 0x02ec}, {0x02ee, 0x02ee}, {0x0370, 0x0374}, {0x0376, 0x0377},
            {0x037a, 0x037d}, {0x037f, 0x037f}, {0x0386, 0x0386}, {0x0388, 0x038a},
            {0x038c, 0x038c}, {0x038e, 0x03a1}, {0x03a3, 0x03f5}, {0x03f7, 0x0481},
            {0x048a, 0x052f}, {0x0531, 0x0556}, {0x0559, 0x0559}, {0x0560, 0x0588},
            {0x05d0, 0x05ea}, {0x05ef, 0x05f2}, {0x0620, 0x064a}, {0x066e, 0x066f},
            {0x0671, 0x06d3}, {0x06d5, 0x06d5}, {0x06e5, 0x06e6}, {0x06ee, 0x06ef},
            {0x06fa, 0x06fc}, {0x06ff, 0x06ff}, {0x0710, 0x0710}, {0x0712, 0x072f},
            {0x074d, 0x07a5}, {0x07b1, 0x07b1}, {0x07ca, 0x07ea}, {0x07f4, 0x07f5},
            {0x07fa, 0x07fa}, {0x0800, 0x0815}, {0x081a, 0x081a}, {0x0824, 0x0824},
            {0x0828, 0x0828}, {0x0840, 0x0858}, {0x0860, 0x086a}, {0x0870, 0x0887},
            {0x0889, 0x088e}, {0x08a0, 0x08c9}, {0x0904, 0x0939}, {0x093d, 0x093d},
            {0x0950, 0x0950}, {0x0958, 0x0961}, {0x0971, 0x0980}, {0x0985, 0x098c},
            {0x098f, 0x0990}, {0x0993, 0x09a8}, {0x09aa, 0x09b0}, {0x09b2, 0x09b2},
            {0x09b6, 0x09b9}, {0x09bd, 0x09bd}, {0x09ce, 0x09ce}, {0x09dc, 0x09dd},
            {0x09df, 0x09e1}, {0x09f0, 0x09f1}, {0x09f4, 0x09f9}, {0x09fc, 0x09fc},
            {0x0a05, 0x0a0a}, {0x0a0f, 0x0a10}, {0x0a13, 0x0a28}, {0x0a2a, 0x0a30},
            {0x0a32, 0x0a33}, {0x0a35, 0x0a36}, {0x0a38, 0x0a39}, {0x0a59, 0x0a5c},
            {0x0a5e, 0x0a5e}, {0x0a72, 0x0a74}, {0x0a85, 0x0a8d}, {0x0a8f, 0x0a91},
            {0x0a93, 0x0aa8}, {0x0aaa, 0x0ab0}, {0x0ab2, 0x0ab3}, {0x0ab5, 0x0ab9},
            {0x0abd, 0x0abd}, {0x0ad0, 0x0ad0}, {0x0ae0, 0x0ae1}, {0x0af9, 0x0af9},
            {0x0b05, 0x0b0c}, {0x0b0f, 0x0b10}, {0x0b13, 0x0b28}, {0x0b2a, 0x0b30},
            {0x0b32, 0x0b33}, {0x0b35, 0x0b39}, {0x0b3d, 0x0b3d}, {0x0b5c, 0x0b5d},
            {0x0b5f, 0x0b61}, {0x0b71, 0x0b77}, {0x0b83, 0x0b83}, {0x0b85, 0x0b8a},
            {0x0b8e, 0x0b90}, {0x0b92, 0x0b95}, {0x0b99, 0x0b9a}, {0x0b9c, 0x0b9c},
            {0x0b9e, 0x0b9f}, {0x0ba3, 0x0ba4}, {0x0ba8, 0x0baa}, {0x0bae, 0x0bb9},
            {0x0bd0, 0x0bd0}, {0x0bf0, 0x0bf2}, {0x0c05, 0x0c0c}, {0x0c0e, 0x0c10},
            {0x0c12, 0x0c28}, {0x0c2a, 0x0c39}, {0x0c3d, 0x0c3d}, {0x0c58, 0x0c5a},
            {0x0c5d, 0x0c5d}, {0x0c60, 0x0c61}, {0x0c78, 0x0c7e}, {0x0c80, 0x0c80},
            {0x0c85, 0x0c8c}, {0x0c8e, 0x0c90}, {0x0c92, 0x0ca8}, {0x0caa, 0x0cb3},
            {0x0cb5, 0x0cb9}, {0x0cbd, 0x0cbd}, {0x0cdd, 0x0cde}, {0x0ce0, 0x0ce1},
            {0x0cf1, 0x0cf2}, {0x0d04, 0x0d0c}, {0x0d0e, 0x0d10}, {0x0d12, 0x0d3a},
            {0x0d3d, 0x0d3d}, {0x0d4e, 0x0d4e}, {0x0d54, 0x0d56}, {0x0d58, 0x0d61},
            {0x0d70, 0x0d78}, {0x0d7a, 0x0d7f}, {0x0d85, 0x0d96}, {0x0d9a, 0x0db1},
            {0x0db3, 0x0dbb}, {0x0dbd, 0x0dbd}, {0x0dc0, 0x0dc6}, {0x0e01, 0x0e30},
            {0x0e32, 0x0e33}, {0x0e40, 0x0e46}, {0x0e81, 0x0e82}, {0x0e84, 0x0e84},
            {0x0e86, 0x0e8a}, {0x0e8c, 0x0ea3}, {0x0ea5, 0x0ea5}, {0x0ea7, 0x0eb0},
            {0x0eb2, 0x0eb3}, {0x0ebd, 0x0ebd}, {0x0ec0, 0x0ec4}, {0x0ec6, 0x0ec6},
            {0x0edc, 0x0edf}, {0x0f00, 0x0f00}, {0x0f2a, 0x0f33}, {0x0f40, 0x0f47},
            {0x0f49, 0x0f6c}, {0x0f88, 0x0f8c}, {0x1000, 0x102a}, {0x103f, 0x103f},
            {0x1050, 0x1055}, {0x105a, 0x105d}, {0x1061, 0x1061}, {0x1065, 0x1066},
            {0x106e, 0x1070}, {0x1075, 0x1081}, {0x108e, 0x108e}, {0x10a0, 0x10c5},
            {0x10c7, 0x10c7}, {0x10cd, 0x10cd}, {0x10d0, 0x10fa}, {0x10fc, 0x1248},
            {0x124a, 0x124d}, {0x1250, 0x1256}, {0x1258, 0x1258}, {0x125a, 0x125d},
            {0x1260, 0x1288}, {0x128a, 0x128d}, {0x1290, 0x12b0}, {0x12b2, 0x12b5},
            {0x12b8, 0x12be}, {0x12c0, 0x12c0}, {0x12c2, 0x12c5}, {0x12c8, 0x12d6},
            {0x12d8, 0x1310}, {0x1312, 0x1315}, {0x1318, 0x135a}, {0x1369, 0x137c},
            {0x1380, 0x138f}, {0x13a0, 0x13f5}, {0x13f8, 0x13fd}, {0x1401, 0x166c},
            {0x166f, 0x167f}, {0x1681, 0x169a}, {0x16a0, 0x16ea}, {0x16ee, 0x16f8},
            {0x1700, 0x1711}, {0x171f, 0x1731}, {0x1740, 0x1751}, {0x1760, 0x176c},
            {0x176e, 0x1770}, {0x1780, 0x17b3}, {0x17d7, 0x17d7}, {0x17dc, 0x17dc},
            {0x17f0, 0x17f9}, {0x1820, 0x1878}, {0x1880, 0x1884}, {0x1887, 0x18a8},
            {0x18aa, 0x18aa}, {0x18b0, 0x18f5}, {0x1900, 0x191e}, {0x1950, 0x196d},
            {0x1970, 0x1974}, {0x1980, 0x19ab}, {0x19b0, 0x19c9}, {0x19da, 0x19da},
            {0x1a00, 0x1a16}, {0x1a20, 0x1a54}, {0x1aa7, 0x1aa7}, {0x1b05, 0x1b33},
            {0x1b45, 0x1b4c}, {0x1b83, 0x1ba0}, {0x1bae, 0x1baf}, {0x1bba, 0x1be5},
            {0x1c00, 0x1c23}, {0x1c4d, 0x1c4f}, {0x1c5a, 0x1c7d}, {0x1c80, 0x1c88},
            {0x1c90, 0x1cba}, {0x1cbd, 0x1cbf}, {0x1ce9, 0x1cec}, {0x1cee, 0x1cf3},
            {0x1cf5, 0x1cf6}, {0x1cfa, 0x1cfa}, {0x1d00, 0x1dbf}, {0x1e00, 0x1f15},
            {0x1f18, 0x1f1d}, {0x1f20, 0x1f45}, {0x1f48, 0x1f4d}, {0x1f50, 0x1f57},
            {0x1f59, 0x1f59}, {0x1f5b, 0x1f5b}, {0x1f5d, 0x1f5d}, {0x1f5f, 0x1f7d},
            {0x1f80, 0x1fb4}, {0x1fb6, 0x1fbc}, {0x1fbe, 0x1fbe}, {0x1fc2, 0x1fc4},
            {0x1fc6, 0x1fcc}, {0x1fd0, 0x1fd3}, {0x1fd6, 0x1fdb}, {0x1fe0, 0x1fec},
            {0x1ff2, 0x1ff4}, {0x1ff6, 0x1ffc}, {0x2070, 0x2071}, {0x2074, 0x2079},
            {0x207f, 0x2089}, {0x2090, 0x209c}, {0x2102, 0x2102}, {0x2107, 0x2107},
            {0x210a, 0x2113}, {0x2115, 0x2115}, {0x2119, 0x211d}, {0x2124, 0x2124},
            {0x2126, 0x2126}, {0x2128, 0x2128}, {0x212a, 0x212d}, {0x212f, 0x2139},
            {0x213c, 0x213f}, {0x2145, 0x2149}, {0x214e, 0x214e}, {0x2150, 0x2189},
            {0x2460, 0x249b}, {0x24ea, 0x24ff}, {0x2776, 0x2793}, {0x2c00, 0x2ce4},
            {0x2ceb, 0x2cee}, {0x2cf2, 0x2cf3}, {0x2cfd, 0x2cfd}, {0x2d00, 0x2d25},
            {0x2d27, 0x2d27}, {0x2d2d, 0x2d2d}, {0x2d30, 0x2d67}, {0x2d6f, 0x2d6f},
            {0x2d80, 0x2d96}, {0x2da0, 0x2da6}, {0x2da8, 0x2dae}, {0x2db0, 0x2db6},
            {0x2db8, 0x2dbe}, {0x2dc0, 0x2dc6}, {0x2dc8, 0x2dce}, {0x2dd0, 0x2dd6},
            {0x2dd8, 0x2dde}, {0x2e2f, 0x2e2f}, {0x3005, 0x3007}, {0x3021, 0x3029},
            {0x3031, 0x3035}, {0x3038, 0x303c}, {0x3041, 0x3096}, {0x309d, 0x309f},
            {0x30a1, 0x30fa}, {0x30fc, 0x30ff}, {0x3105, 0x312f}, {0x3131, 0x318e},
            {0x3192, 0x3195}, {0x31a0, 0x31bf}, {0x31f0, 0x31ff}, {0x3220, 0x3229},
            {0x3248, 0x324f}, {0x3251, 0x325f}, {0x3280, 0x3289}, {0x32b1, 0x32bf},
            {0x3400, 0x4dbf}, {0x4e00, 0xa48c}, {0xa4d0, 0xa4fd}, {0xa500, 0xa60c},
            {0xa610, 0xa61f}, {0xa62a, 0xa62b}, {0xa640, 0xa66e}, {0xa67f, 0xa69d},
            {0xa6a0, 0xa6ef}, {0xa717, 0xa71f}, {0xa722, 0xa788}, {0xa78b, 0xa7ca},
            {0xa7d0, 0xa7d1}, {0xa7d3, 0xa7d3}, {0xa7d5, 0xa7d9}, {0xa7f2, 0xa801},
            {0xa803, 0xa805}, {0xa807, 0xa80a}, {0xa80c, 0xa822}, {0xa830, 0xa835},
            {0xa840, 0xa873}, {0xa882, 0xa8b3}, {0xa8f2, 0xa8f7}, {0xa8fb, 0xa8fb},
            {0xa8fd, 0xa8fe}, {0xa90a, 0xa925}, {0xa930, 0xa946}, {0xa960, 0xa97c},
            {0xa984, 0xa9b2}, {0xa9cf, 0xa9cf}, {0xa9e0, 0xa9e4}, {0xa9e6, 0xa9ef},
            {0xa9fa, 0xa9fe}, {0xaa00, 0xaa28}, {0xaa40, 0xaa42}, {0xaa44, 0xaa4b},
            {0xaa60, 0xaa76}, {0xaa7a, 0xaa7a}, {0xaa7e, 0xaaaf}, {0xaab1, 0xaab1},
            {0xaab5, 0xaab6}, {0xaab9, 0xaabd}, {0xaac0, 0xaac0}, {0xaac2, 0xaac2},
            {0xaadb, 0xaadd}, {0xaae0, 0xaaea}, {0xaaf2, 0xaaf4}, {0xab01, 0xab06},
            {0xab09, 0xab0e}, {0xab11, 0xab16}, {0xab20, 0xab26}, {0xab28, 0xab2e},
            {0xab30, 0xab5a}, {0xab5c, 0xab69}, {0xab70, 0xabe2}, {0xac00, 0xd7a3},
            {0xd7b0, 0xd7c6}, {0xd7cb, 0xd7fb}, {0xf900, 0xfa6d}, {0xfa70, 0xfad9},
            {0xfb00, 0xfb06}, {0xfb13, 0xfb17}, {0xfb1d, 0xfb1d}, {0xfb1f, 0xfb28},
            {0xfb2a, 0xfb36}, {0xfb38, 0xfb3c}, {0xfb3e, 0xfb3e}, {0xfb40, 0xfb41},
            {0xfb43, 0xfb44}, {0xfb46, 0xfbb1}, {0xfbd3, 0xfd3d}, {0xfd50, 0xfd8f},
            {0xfd92, 0xfdc7}, {0xfdf0, 0xfdfb}, {0xfe70, 0xfe74}, {0xfe76, 0xfefc},
            {0xff21, 0xff3a}, {0xff41, 0xff5a}, {0xff66, 0xffbe}, {0xffc2, 0xffc7},
            {0xffca, 0xffcf}, {0xffd2, 0xffd7}, {0xffda, 0xffdc},
        };
        inline constexpr LowerRange LowerRanges[] = {
            {0x0041, 0x005a, 1, 32}, {0x00c0, 0x00d6, 1, 32}, {0x00d8, 0x00de, 1, 32}, {0x0100, 0x012e, 2, 1},
            {0x0132, 0x0136, 2, 1}, {0x0139, 0x0147, 2, 1}, {0x014a, 0x0176, 2, 1}, {0x0178, 0x0178, 1, -121},
            {0x0179, 0x017d, 2, 1}, {0x0181, 0x0181, 1, 210}, {0x0182, 0x0184, 2, 1}, {0x0186, 0x0186, 1, 206},
            {0x0187, 0x0187, 2, 1}, {0x0189, 0x018a, 1, 205}, {0x018b, 0x018b, 1, 1}, {0x018e, 0x018e, 1, 79},
            {0x018f, 0x018f, 1, 202}, {0x0190, 0x0190, 1, 203}, {0x0191, 0x0191, 2, 1}, {0x0193, 0x0193, 1, 205},
            {0x0194, 0x0194, 2, 207}, {0x0196, 0x0196, 1, 211}, {0x0197, 0x0197, 1, 209}, {0x0198, 0x0198, 1, 1},
            {0x019c, 0x019c, 1, 211}, {0x019d, 0x019d, 2, 213}, {0x019f, 0x019f, 1, 214}, {0x01a0, 0x01a4, 2, 1},
            {0x01a6, 0x01a6, 1, 218}, {0x01a7, 0x01a7, 2, 1}, {0x01a9, 0x01a9, 1, 218}, {0x01ac, 0x01ac, 2, 1},
            {0x01ae, 0x01ae, 1, 218}, {0x01af, 0x01af, 2, 1}, {0x01b1, 0x01b2, 1, 217}, {0x01b3, 0x01b5, 2, 1},
            {0x01b7, 0x01b7, 1, 219}, {0x01b8, 0x01b8, 1, 1}, {0x01bc, 0x01bc, 1, 1}, {0x01c4, 0x01c4, 1, 2},
            {0x01c5, 0x01c5, 2, 1}, {0x01c7, 0x01c7, 1, 2}, {0x01c8, 0x01c8, 2, 1}, {0x01ca, 0x01ca, 1, 2},
            {0x01cb, 0x01db, 2, 1}, {0x01de, 0x01ee, 2, 1}, {0x01f1, 0x01f1, 1, 2}, {0x01f2, 0x01f4, 2, 1},
            {0x01f6, 0x01f6, 1, -97}, {0x01f7, 0x01f7, 1, -56}, {0x01f8, 0x021e, 2, 1}, {0x0220, 0x0220, 2, -130},
            {0x0222, 0x0232, 2, 1}, {0x023a, 0x023a, 1, 10795}, {0x023b, 0x023b, 2, 1}, {0x023d, 0x023d, 1, -163},
            {0x023e, 0x023e, 1, 10792}, {0x0241, 0x0241, 2, 1}, {0x0243, 0x0243, 1, -195}, {0x0244, 0x0244, 1, 69},
            {0x0245, 0x0245, 1, 71}, {0x0246, 0x024e, 2, 1}, {0x0370, 0x0372, 2, 1}, {0x0376, 0x0376, 1, 1},
            {0x037f, 0x037f, 1, 116}, {0x0386, 0x0386, 2, 38}, {0x0388, 0x038a, 1, 37}, {0x038c, 0x038c, 2, 64},
            {0x038e, 0x038f, 1, 63}, {0x0391, 0x03a1, 1, 32}, {0x03a3, 0x03ab, 1, 32}, {0x03cf, 0x03cf, 1, 8},
            {0x03d8, 0x03ee, 2, 1}, {0x03f4, 0x03f4, 1, -60}, {0x03f7, 0x03f7, 2, 1}, {0x03f9, 0x03f9, 1, -7},
            {0x03fa, 0x03fa, 1, 1}, {0x03fd, 0x03ff, 1, -130}, {0x0400, 0x040f, 1, 80}, {0x0410, 0x042f, 1, 32},
            {0x0460, 0x0480, 2, 1}, {0x048a, 0x04be, 2, 1}, {0x04c0, 0x04c0, 1, 15}, {0x04c1, 0x04cd, 2, 1},
            {0x04d0, 0x052e, 2, 1}, {0x0531, 0x0556, 1, 48}, {0x10a0, 0x10c5, 1, 7264}, {0x10c7, 0x10c7, 1, 7264},
            {0x10cd, 0x10cd, 1, 7264}, {0x13a0, 0x13ef, 1, 38864}, {0x13f0, 0x13f5, 1, 8}, {0x1c90, 0x1cba, 1, -3008},
            {0x1cbd, 0x1cbf, 1, -3008}, {0x1e00, 0x1e94, 2, 1}, {0x1e9e, 0x1e9e, 2, -7615}, {0x1ea0, 0x1efe, 2, 1},
            {0x1f08, 0x1f0f, 1, -8}, {0x1f18, 0x1f1d, 1, -8}, {0x1f28, 0x1f2f, 1, -8}, {0x1f38, 0x1f3f, 1, -8},
            {0x1f48, 0x1f4d, 1, -8}, {0x1f59, 0x1f5f, 2, -8}, {0x1f68, 0x1f6f, 1, -8}, {0x1f88, 0x1f8f, 1, -8},
            {0x1f98, 0x1f9f, 1, -8}, {0x1fa8, 0x1faf, 1, -8}, {0x1fb8, 0x1fb9, 1, -8}, {0x1fba, 0x1fbb, 1, -74},
            {0x1fbc, 0x1fbc, 1, -9}, {0x1fc8, 0x1fcb, 1, -86}, {0x1fcc, 0x1fcc, 1, -9}, {0x1fd8, 0x1fd9, 1, -8},
            {0x1fda, 0x1fdb, 1, -100}, {0x1fe8, 0x1fe9, 1, -8}, {0x1fea, 0x1feb, 1, -112}, {0x1fec, 0x1fec, 1, -7},
            {0x1ff8, 0x1ff9, 1, -128}, {0x1ffa, 0x1ffb, 1, -126}, {0x1ffc, 0x1ffc, 1, -9}, {0x2126, 0x2126, 1, -7517},
            {0x212a, 0x212a, 1, -8383}, {0x212b, 0x212b, 1, -8262}, {0x2132, 0x2132, 1, 28}, {0x2160, 0x216f, 1, 16},
            {0x2183, 0x2183, 1, 1}, {0x24b6, 0x24cf, 1, 26}, {0x2c00, 0x2c2f, 1, 48}, {0x2c60, 0x2c60, 2, 1},
            {0x2c62, 0x2c62, 1, -10743}, {0x2c63, 0x2c63, 1, -3814}, {0x2c64, 0x2c64, 1, -10727}, {0x2c67, 0x2c6b, 2, 1},
            {0x2c6d, 0x2c6d, 1, -10780}, {0x2c6e, 0x2c6e, 1, -10749}, {0x2c6f, 0x2c6f, 1, -10783}, {0x2c70, 0x2c70, 2, -10782},
            {0x2c72, 0x2c72, 1, 1}, {0x2c75, 0x2c75, 1, 1}, {0x2c7e, 0x2c7f, 1, -10815}, {0x2c80, 0x2ce2, 2, 1},
            {0x2ceb, 0x2ced, 2, 1}, {0x2cf2, 0x2cf2, 1, 1}, {0xa640, 0xa66c, 2, 1}, {0xa680, 0xa69a, 2, 1},
            {0xa722, 0xa72e, 2, 1}, {0xa732, 0xa76e, 2, 1}, {0xa779, 0xa77b, 2, 1}, {0xa77d, 0xa77d, 1, -35332},
            {0xa77e, 0xa786, 2, 1}, {0xa78b, 0xa78b, 2, 1}, {0xa78d, 0xa78d, 1, -42280}, {0xa790, 0xa792, 2, 1},
            {0xa796, 0xa7a8, 2, 1}, {0xa7aa, 0xa7aa, 1, -42308}, {0xa7ab, 0xa7ab, 1, -42319}, {0xa7ac, 0xa7ac, 1, -42315},
            {0xa7ad, 0xa7ad, 1, -42305}, {0xa7ae, 0xa7ae, 2, -42308}, {0xa7b0, 0xa7b0, 1, -42258}, {0xa7b1, 0xa7b1, 1, -42282},
            {0xa7b2, 0xa7b2, 1, -42261}, {0xa7b3, 0xa7b3, 1, 928}, {0xa7b4, 0xa7c2, 2, 1}, {0xa7c4, 0xa7c4, 1, -48},
            {0xa7c5, 0xa7c5, 1, -42307}, {0xa7c6, 0xa7c6, 1, -35384}, {0xa7c7, 0xa7c9, 2, 1}, {0xa7d0, 0xa7d0, 1, 1},
            {0xa7d6, 0xa7d8, 2, 1}, {0xa7f5, 0xa7f5, 1, 1}, {0xff21, 0xff3a, 1, 32},
        };

        inline bool RunChar(char16_t ch)
        {
            const auto at = std::lower_bound(std::begin(WordRanges), std::end(WordRanges), ch,
                [](const WordRange& range, char16_t code) { return range.last < code; });
            return at != std::end(WordRanges) && at->first <= ch;
        }

        inline char16_t ToLower(char16_t ch)
        {
            const auto at = std::lower_bound(std::begin(LowerRanges), std::end(LowerRanges), ch,
                [](const LowerRange& range, char16_t code) { return range.last < code; });
            if (at == std::end(LowerRanges) || at->first > ch || (ch - at->first) % at->stride != 0) return ch;
            return static_cast<char16_t>(ch + at->offset);
        }

        inline bool IsSpace(char16_t ch)
        {
            return (ch >= 0x09 && ch <= 0x0d) || (ch >= 0x1c && ch <= 0x20) || ch == 0x85 || ch == 0xa0 ||
                ch == 0x1680 || (ch >= 0x2000 && ch <= 0x200a) || ch == 0x2028 || ch == 0x2029 ||
                ch == 0x202f || ch == 0x205f || ch == 0x3000;
        }

        inline std::u16string Fold(std::u16string_view value)
        {
            std::u16string key(value);
            for (auto& ch : key) ch = ch == RightQuote ? u'\'' : ToLower(ch);
            return key;
        }

        inline int Visible(std::u16string_view word)
        {
            return int(word.size() - std::count(word.begin(), word.end(), SoftHyphen));
        }

        inline std::u16string StripHyphens(std::u16string_view word)
        {
            std::u16string clean(word);
            std::erase(clean, SoftHyphen);
            return clean;
        }

        template<class Part>
        void Split(std::u16string_view text, std::u16string_view separator, Part&& part)
        {
            std::size_t end = text.find(separator);
            while (end != std::u16string_view::npos)
            {
                part(text.substr(0, end));
                text.remove_prefix(end + separator.size());
                end = text.find(separator);
            }
            part(text);
        }

        inline std::vector<std::u16string_view> SpaceWords(std::u16string_view line)
        {
            std::vector<std::u16string_view> words;
            std::size_t i = 0;
            while (i < line.size())
            {
                while (i < line.size() && IsSpace(line[i])) ++i;
                std::size_t end = i;
                while (end < line.size() && !IsSpace(line[end])) ++end;
                if (end > i) words.push_back(line.substr(i, end - i));
                i = end;
            }
            return words;
        }

        // Prefer the latest natural or discretionary break that fits; otherwise insert a hyphen.
        inline std::pair<std::u16string, std::u16string> SplitLongWord(std::u16string_view word, int cols)
        {
            std::size_t best = std::u16string_view::npos;
            bool add = false;
            int visible = 0;
            for (std::size_t i = 0; i < word.size(); ++i)
            {
                if (word[i] == SoftHyphen)
                {
                    if (visible + 1 <= cols) { best = i; add = true; }
                    continue;
                }
                ++visible;
                if (word[i] == u'-' && visible <= cols && i + 1 < word.size())
                {
                    best = i + 1;
                    add = false;
                }
            }
            if (best != std::u16string_view::npos)
            {
                auto head = StripHyphens(word.substr(0, best));
                if (add) head += u'-';
                return {std::move(head), std::u16string(word.substr(best + std::size_t(add)))};
            }
            const auto plain = StripHyphens(word);
            const auto cut = std::min(plain.size(), std::size_t(std::max(1, cols - 1)));
            return {plain.substr(0, cut) + u'-', plain.substr(cut)};
        }

        inline std::vector<std::u16string> WrapLines(std::u16string_view text, int cols)
        {
            std::vector<std::u16string> lines, words;
            Split(text, u" ", [&](std::u16string_view word)
            {
                if (word.size() == 1 && word.front() == MiddleDot && !words.empty())
                    words.back() += MiddleTail;
                else words.emplace_back(word);
            });

            std::u16string line;
            for (auto& word : words)
            {
                while (!word.empty() && Visible(word) > cols)
                {
                    if (!line.empty())
                    {
                        lines.push_back(std::move(line));
                        line.clear();
                    }
                    auto [head, rest] = SplitLongWord(word, cols);
                    lines.push_back(std::move(head));
                    word = std::move(rest);
                }
                word = StripHyphens(word);
                if (line.empty()) line = std::move(word);
                else if (int(line.size() + 1 + word.size()) <= cols)
                {
                    line += u' ';
                    line += word;
                }
                else if (word.ends_with(MiddleTail) && int(line.size() + 1 + word.size() - 2) <= cols)
                {
                    line += u' ';
                    line.append(word, 0, word.size() - 2);
                    lines.push_back(std::move(line));
                    line.clear();
                }
                else
                {
                    lines.push_back(std::move(line));
                    line = std::move(word);
                }
            }
            if (!line.empty()) lines.push_back(std::move(line));
            return lines;
        }

        inline std::vector<std::u16string> WrapLabel(std::u16string_view text, int cols)
        {
            std::vector<std::u16string> lines;
            std::u16string line;
            Split(text, MiddleJoin, [&](std::u16string_view part)
            {
                if (line.empty()) line = part;
                else if (Visible(line) + 3 + Visible(part) <= cols)
                {
                    line += MiddleJoin;
                    line += part;
                }
                else
                {
                    lines.push_back(StripHyphens(line));
                    line = part;
                }
                if (Visible(line) <= cols) return;
                auto wrapped = WrapLines(line, cols);
                line.clear();
                if (wrapped.empty()) return;
                line = std::move(wrapped.back());
                for (std::size_t i = 0; i + 1 < wrapped.size(); ++i)
                    lines.push_back(std::move(wrapped[i]));
            });
            line = StripHyphens(line);
            if (!line.empty()) lines.push_back(std::move(line));
            return lines;
        }
    }

    class HyphenTable
    {
    public:
        // The original PhoneHyphens.txt: a language followed by whitespace-separated marked words.
        static HyphenTable Parse(std::u16string_view source)
        {
            HyphenTable table;
            detail::Split(source, u"\n", [&](std::u16string_view line)
            {
                const auto words = detail::SpaceWords(line);
                if (words.empty() || line.front() == u'#') return;
                auto& language = table.Languages[std::u16string(words.front())];
                for (std::size_t i = 1; i < words.size(); ++i)
                {
                    std::u16string word;
                    std::vector<std::size_t> marks;
                    for (const auto ch : words[i])
                    {
                        if (ch == detail::MiddleDot) marks.push_back(word.size());
                        else word += ch;
                    }
                    language.insert_or_assign(detail::Fold(word), std::move(marks));
                }
            });
            return table;
        }

        // Only tokens longer than a whole line are marked. Punctuation and NBSP stay in the token.
        std::u16string Mark(std::u16string text, int cols, std::u16string_view language) const
        {
            const auto found = Languages.find(language);
            if (found == Languages.end() || found->second.empty()) return text;
            int run = 0;
            const bool longToken = std::any_of(text.begin(), text.end(), [&](char16_t ch)
            {
                if (ch == u' ') run = 0;
                return ch != u' ' && ch != SoftHyphen && ++run > cols;
            });
            if (!longToken) return text;
            std::u16string changed;
            bool first = true;
            detail::Split(text, u" ", [&](std::u16string_view word)
            {
                if (!first) changed += u' ';
                first = false;
                if (detail::Visible(word) > cols) MarkWord(changed, word, found->second);
                else changed += word;
            });
            return changed;
        }

    private:
        using Words = std::map<std::u16string, std::vector<std::size_t>, std::less<>>;
        std::map<std::u16string, Words, std::less<>> Languages;

        static void MarkWord(std::u16string& out, std::u16string_view token, const Words& words)
        {
            std::size_t done = 0, i = 0;
            while (i < token.size())
            {
                if (!detail::RunChar(token[i])) { ++i; continue; }
                const std::size_t start = i;
                do
                {
                    while (i < token.size() && detail::RunChar(token[i])) ++i;
                    if (i + 1 >= token.size() || (token[i] != u'\'' && token[i] != detail::RightQuote) ||
                        !detail::RunChar(token[i + 1]))
                        break;
                    ++i;
                }
                while (i < token.size());
                const auto run = token.substr(start, i - start);
                const auto entry = words.find(detail::Fold(run));
                if (entry == words.end() || entry->second.empty()) continue;

                out += token.substr(done, start - done);
                const auto& marks = entry->second;
                std::size_t mark = 0;
                for (std::size_t n = 0; n < run.size(); ++n)
                {
                    while (mark < marks.size() && marks[mark] == n)
                    {
                        out += SoftHyphen;
                        ++mark;
                    }
                    out += run[n];
                }
                done = i;
            }
            out += token.substr(done);
        }
    };

    // FrontRoomsPhoneCanvas.Type.Wrap, Latin/Cyrillic branch. One logical paragraph or label in,
    // physical-width lines out. An empty dictionary preserves explicit and forced breaks.
    inline std::vector<std::u16string> Wrap(std::u16string_view text, int widthDots, int typeScale,
        std::u16string_view language, const HyphenTable& hyphens, bool label = false,
        std::vector<std::u16string>* broken = nullptr)
    {
        std::u16string normalized;
        normalized.reserve(text.size());
        for (std::size_t i = 0; i < text.size();) normalized += NextUnit(text, i);
        const int type = typeScale == 2 ? 2 : 1;
        const auto requested = std::int64_t(widthDots) + type;
        const int pitch = Advance * type;
        const int cols = int(requested / pitch) - (requested % pitch < 0 ? 1 : 0);
        const auto marked = hyphens.Mark(std::move(normalized), cols, language);
        if (broken)
            detail::Split(marked, u" ", [&](std::u16string_view word)
            {
                if (detail::Visible(word) > cols) broken->emplace_back(word);
            });
        return label ? detail::WrapLabel(marked, cols) : detail::WrapLines(marked, cols);
    }
}
