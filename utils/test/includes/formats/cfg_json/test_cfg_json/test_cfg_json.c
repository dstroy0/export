// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cfg_json.c: the cases of the reader of JSON (includes/formats/cfg_json/cfg_json.c). The json module of Python
// is the judge of the texts and of the strings. It says how many tokens each text has, or that it is no JSON
#include "formats/cfg_json/cfg_json.h"
#include "memoria_operor/memoria_operor.h"
#include "utils/test/support/suite.h"

#define COUNT_OF(items) ((unsigned int)(sizeof(items) / sizeof((items)[0])))
#define TOKENS 128u

typedef struct
{
    const char *text;
    unsigned int length;
    unsigned int tokens;
} TextCase;

typedef struct
{
    const char *text;
    const char *want;
    int reads;
} StringCase;

// a text with the tokens that it has, or 0 for one that is no JSON
static const TextCase s_texts[] = {
    {"\042\303\251:\042", 5u, 1u},
    {"\042b0{a\042", 6u, 1u},
    {"\042-:b0{a\042", 8u, 1u},
    {"\042-0{a\042", 6u, 1u},
    {"{\042a\042:true}", 10u, 3u},
    {"{\042ea\042:true}", 11u, 3u},
    {"\042{]}a[\042", 7u, 1u},
    {"\042{}a[\042", 6u, 1u},
    {"\042.{]}a[\042", 8u, 1u},
    {"null", 4u, 1u},
    {"{\012\042a\042\012:true,\012\042c\042\012:[],\012\042c\042\012:[ true, -0 ]}", 40u, 9u},
    {"{\012\042a\042\012:true,\012\042cE\042\012:[],\012\042c\042\012:[ true, -0 ]}", 41u, 9u},
    {"[]", 2u, 1u},
    {"1.5", 3u, 1u},
    {"1e5", 3u, 1u},
    {"\042a\042", 3u, 1u},
    {"\042a \042", 4u, 1u},
    {"[false]", 7u, 2u},
    {"-2.25e3", 7u, 1u},
    {"4306", 4u, 1u},
    {"{\011\042a\042\011:[],\011\042b\042\011:[ ]}", 20u, 5u},
    {"[ ]", 3u, 1u},
    {"{\042b\042:{ \042a\042 :[\042]}0:\303\251\042,0,4754], \042b\042 :0.0, \042c\042 :7e-1}}", 52u, 12u},
    {"1437", 4u, 1u},
    {"1624", 4u, 1u},
    {"164", 3u, 1u},
    {"4433", 4u, 1u},
    {"-433", 4u, 1u},
    {"{\042c\042:-43}", 9u, 3u},
    {"[\042]] 00\042,\042,}\042]", 14u, 3u},
    {"{\042c\042:{\042a\042:0,\042b\042:{\011\042a\042\011:\042,\042,\011\042b\042\011:2290}}}", 40u, 11u},
    {"\042[0}:\042", 6u, 1u},
    {"\042[0E}:\042", 7u, 1u},
    {"\042\303\251b\303\251\042", 7u, 1u},
    {"\042\042", 2u, 1u},
    {"\042\042\012", 3u, 1u},
    {"\042,\042", 3u, 1u},
    {"\042b }, \042", 7u, 1u},
    {"\042b: }, \042", 8u, 1u},
    {"\042b , \042", 6u, 1u},
    {"{\042b\042:421,\042c\042:3214,\042c\042:-2.25e3}", 30u, 7u},
    {"{\042b\042:421,\042-\042:3214,\042c\042:-2.25e3}", 30u, 7u},
    {"{\042b\042:421,\042c\042:32E14,\042c\042:-2.25e3}", 31u, 7u},
    {"{\042b\042:{\042b\042:{\015\012\042a\042\015\012:103,\015\012\042c\042\015\012:1E+2}},\042c\042:true}", 47u, 11u},
    {"{\015\012\042a\042\015\012:7e-1,\015\012\042a\042\015\012:3975}", 27u, 5u},
    {"{\015\012\042-\042\015\012:7e-1,\015\012\042a\042\015\012:3975}", 27u, 5u},
    {"{\015\012\042a\042\015\012:7e1,\015\012\042a\042\015\012:3975}", 26u, 5u},
    {"\042[]] \042", 6u, 1u},
    {"\042[]]]\042", 6u, 1u},
    {"0", 1u, 1u},
    {"false", 5u, 1u},
    {"\042 b[],\042", 7u, 1u},
    {"\042 b[,\042", 6u, 1u},
    {"\042 0b[],\042", 8u, 1u},
    {"true", 4u, 1u},
    {"2606", 4u, 1u},
    {"\042[\042", 3u, 1u},
    {"{\042a\042:\0420]}a,\042}", 13u, 3u},
    {"{\011\042b\042\011:533,\011\042a\042\011:{\042a\042:\042\042,\042b\042:[-2.25e3]},\011\042b\042\011:true}", 51u, 12u},
    {"834", 3u, 1u},
    {"{\012\042b\042\012:{\015\012\042c\042\015\012:null},\012\042b\042\012:\042\042,\012\042a\042\012:\042\042}", 40u, 9u},
    {"{\012\042b\042\012:{\015\012\042c\042\015\012:null},\012\042b,\042\012:\042\042,\012\042a\042\012:\042\042}", 41u, 9u},
    {"{\042a\042:[\011\042\042,\011{\015\012\042a\042\015\012:[ ]},\011[]\011],\042b\042:[],\042b\042:0}", 44u, 12u},
    {"\042: [\042", 5u, 1u},
    {"\042:[\042", 4u, 1u},
    {"\042:e [\042", 6u, 1u},
    {"[ -2.25e3 ]", 11u, 2u},
    {"[ -2.2e3 ]", 10u, 2u},
    {"\042,\303\251\042", 5u, 1u},
    {"4908", 4u, 1u},
    {"490", 3u, 1u},
    {"[[\012{\042c\042:1.5,\042a\042:[ ],\042a\042:false}\012],\042b b\303\251\042,[4585]]", 48u, 12u},
    {"\042}b0\042", 5u, 1u},
    {"\042{}b0\042", 6u, 1u},
    {"[2654,3920]", 11u, 3u},
    {"[2654,390]", 10u, 3u},
    {"\042,ba{\042", 6u, 1u},
    {"\042,ba\042", 5u, 1u},
    {"\042b0b}]\042", 7u, 1u},
    {"\042b00b}]\042", 8u, 1u},
    {"\042b }b:\042", 7u, 1u},
    {"[\011true\011]", 8u, 2u},
    {"{\011\042a\042\011:0.0}", 11u, 3u},
    {"[\012-0\012]", 6u, 2u},
    {"{\012}", 3u, 1u},
    {"3699", 4u, 1u},
    {"369", 3u, 1u},
    {"\0420 \042", 4u, 1u},
    {"{\042a\042:3222,\042b\042:\042:0,\042}", 20u, 5u},
    {"[{\015\012\042a\042\015\012:true,\015\012\042b\042\015\012:\0420{}a:\042,\015\012\042a\042\015\012:false}]", 46u, 8u},
    {"[{\015\012\042a\042\015\012:true,\015\012\042b\042\015\012:\0420{}a\042,\015\012\042a\042\015\012:false}]", 45u, 8u},
    {"4608", 4u, 1u},
    {"4.08", 4u, 1u},
    {"3625", 4u, 1u},
    {"{ \042a\042 :{ \042b\042 :null}, \042a\042 :{\042c\042:2752}}", 37u, 9u},
    {"{ \042a\042 :{ \042b\042 :null}, \042a-\042 :{\042c\042:2752}}", 38u, 9u},
    {"2008", 4u, 1u},
    {"474", 3u, 1u},
    {"\042}},\042", 5u, 1u},
    {"\042},\042", 4u, 1u},
    {"{\012\042c\042\012:\0420{\042}", 12u, 3u},
    {"{\042c\042\012:\0420{\042}", 11u, 3u},
    {"[ \042[]\042 ]", 8u, 2u},
    {"[\042[]\042 ]", 7u, 2u},
    {"4832", 4u, 1u},
    {"483", 3u, 1u},
    {"-0", 2u, 1u},
    {"{\042a\042:\042:\042,\042a\042:[\015\012[\0122192,\012null,\012498\012]\015\012]}", 39u, 9u},
    {"{\011\042c\042\011:\042,:{b[\042,\011\042a\042\011:2975,\011\042a\042\011:-2.25e3}", 40u, 7u},
    {"{\011\042c\042\011:\042,:{b+\042,\011\042a\042\011:2975,\011\042a\042\011:-2.25e3}", 40u, 7u},
    {"[\0121489\012]", 8u, 2u},
    {"[\012 1489\012]", 9u, 2u},
    {"[\0121489]", 7u, 2u},
    {"\042{\303\251}b\042", 7u, 1u},
    {"\042{\303\251 }b\042", 8u, 1u},
    {"\042\303\251,b\042", 6u, 1u},
    {"1E+2", 4u, 1u},
    {"625", 3u, 1u},
    {"20", 2u, 1u},
    {"[ {\011\042c\042\011:{\042a\042:\042\042,\042b\042:0}}, 7e-1, [\042b,[b,\042,{\012}] ]", 47u, 12u},
    {"{\011\042c\042\011:{\012\042a\042\012:[\0123546\012],\012\042b\042\012:false,\012\042b\042\012:26}}", 45u, 10u},
    {"2189", 4u, 1u},
    {"7e-1", 4u, 1u},
    {"[ \042]\042, {\012\042b\042\012:[3274]} ]", 23u, 6u},
    {"[ \042,\042, {\012\042b\042\012:[3274]} ]", 23u, 6u},
    {"2709", 4u, 1u},
    {"79", 2u, 1u},
    {"270", 3u, 1u},
    {"\042{a{[\042", 6u, 1u},
    {"\042 {a{[\042", 7u, 1u},
    {"\042}b{b\303\251\042", 8u, 1u},
    {"\042}b{b-\303\251\042", 9u, 1u},
    {"\042}.b{b\303\251\042", 9u, 1u},
    {"1387", 4u, 1u},
    {"138", 3u, 1u},
    {"\042 bb\042", 5u, 1u},
    {"\042 0bb\042", 6u, 1u},
    {"\042], \042", 5u, 1u},
    {"\042\303\251 []\042", 7u, 1u},
    {"[\012{\015\012\042b\042\015\012:{\012\042c\042\012:\042[\042,\012\042c\042\012:{}}},\0123603\012]", 40u, 9u},
    {"0.0", 3u, 1u},
    {" 0.0", 4u, 1u},
    {"{\042a\042:{ \042b\042 :\042,\042, \042c\042 :4015}}", 28u, 7u},
    {"\042:,}b:\042", 7u, 1u},
    {"\042E,}:\042", 6u, 1u},
    {"\042.:,}b:\042", 8u, 1u},
    {"[\042]bba[\042]", 9u, 2u},
    {"[\042.]ba[\042]", 9u, 2u},
    {"[\012false,\012\042b}:\042,\0123413\012]", 22u, 4u},
    {"[\012false,\012\042b}:\042,\012413\012]", 21u, 4u},
    {"\042\303\251:", 4u, 0u},
    {"\012\303\251:\042", 5u, 0u},
    {"{\042a\042:tru.}", 10u, 0u},
    {"nu.l", 4u, 0u},
    {"nul", 3u, 0u},
    {"{\012\042a\042\012:true,\012\042c\042\012:[],\012,c\042\012:[ rue, -0 ]}", 39u, 0u},
    {"]", 1u, 0u},
    {"[]:", 3u, 0u},
    {"e15", 3u, 0u},
    {"[f-lse]", 7u, 0u},
    {"[false", 6u, 0u},
    {".1.5", 4u, 0u},
    {"1.5+", 4u, 0u},
    {"-2.25-e3", 8u, 0u},
    {"-2.25e3,", 8u, 0u},
    {"430:6", 5u, 0u},
    {"430\0016", 5u, 0u},
    {"{\011\042a\042\011:[e,\011\042b\042\011:[ ]}", 20u, 0u},
    {"{\011\042a\042\011:[],[\042b\042\011:[ ]}", 20u, 0u},
    {"nu,l", 4u, 0u},
    {"[ +:", 4u, 0u},
    {"[ ]e", 4u, 0u},
    {"{\042b\042:{ \042a\042 :[\042]}0:\303\251\042,0,4754], b\042 :0.0, \042c\042 :7e-1}}", 51u, 0u},
    {"{\042b:{ \042a\042 :[\042]}0:\303\251\042,0,4754], \042b\042 :0.0, \042c\042 :7e-1}}", 51u, 0u},
    {"1{37", 4u, 0u},
    {"143+7", 5u, 0u},
    {"162t4", 5u, 0u},
    {"\0014433", 5u, 0u},
    {"[t ]", 4u, 0u},
    {"[\042,]", 4u, 0u},
    {"{,\042c\042:-43}", 10u, 0u},
    {"{\042c\042:-43}t", 10u, 0u},
    {".[\042]] 00\042,\042,}\042]", 15u, 0u},
    {"[\042]] 00\042,\042,}\042],", 15u, 0u},
    {"{\042c\042:{\042a\042:0,\042b\042:{\011\042a\042\011:\042,\042,\011\042b\0420:2290}}}", 40u, 0u},
    {"{c\042:{\042a\042:0,\042b\042:{\011\042a\042\011:\042,\042,\011\042b\042\011:2290}}}", 39u, 0u},
    {"[0}:[", 5u, 0u},
    {"\042b\303\251\012\042", 6u, 0u},
    {"\042\303\251b\042\303\251\042", 8u, 0u},
    {"E\042", 2u, 0u},
    {"\042,\0421", 4u, 0u},
    {"],\042", 3u, 0u},
    {"\012t\042\042", 4u, 0u},
    {"\042", 1u, 0u},
    {"n.ll", 4u, 0u},
    {"nul0", 4u, 0u},
    {"{\042b\042:{\042b\042:{\015\012\042a\042\015\012:103,\015\012\012\042c\042\015\012:1E+2}},0\042c\042:true}", 49u, 0u},
    {"{\042b\042:{{b\042:{\015\012\042a\042\015\012:103,\015\012\042c\042\015\012:1E+2}},\042c\042:true}", 47u, 0u},
    {"\042[]] \042\001.", 8u, 0u},
    {"", 0u, 0u},
    {"fas.e", 5u, 0u},
    {"tr}ue", 5u, 0u},
    {"0ru", 3u, 0u},
    {"260]", 4u, 0u},
    {"2{6", 3u, 0u},
    {"\042::", 3u, 0u},
    {"{\042a\042:\0420\042}a,\042}", 13u, 0u},
    {"\042a\042:\0420]}a,\042}", 12u, 0u},
    {"{\011\042b\042\011:533,\011\042a\042\011:{\042a\042:\042\042,\042b\042:[-2.25e3]},\011\042b\042.:true}", 51u, 0u},
    {"{\011\042b\042\011:533,\011]a\042\011:{\042a\042:\042\042,\042b\042:[-2.25e3]},\011\042b\042\011:true}", 51u, 0u},
    {"8}4", 3u, 0u},
    {"8{4:", 4u, 0u},
    {"{\012\042b\042\012:{\015\012\042c\042\015\012:null},\012\042b\042\012:\042\042,\012\042a\012:\042\042}", 39u, 0u},
    {"{\042a\042:[\011\042\042.\011{\015\012\042a\042\015\012:[ ]},\011[]\011],\042b\042:[],\042b\042:0}", 44u, 0u},
    {"\042{", 2u, 0u},
    {"t\042\042", 3u, 0u},
    {"\042\042,", 3u, 0u},
    {"E\042\042", 3u, 0u},
    {"n}-l", 4u, 0u},
    {"ntull", 5u, 0u},
    {" -2.25e3 ]", 10u, 0u},
    {"\042,\303\251\042}", 6u, 0u},
    {"\042,\303\251{", 5u, 0u},
    {",908", 4u, 0u},
    {"[[\012{\042c\042:1.5,\042a\042:[ ],\042a\042:fa0lse}\012],\042b b\303\251\042,e4585]]", 49u, 0u},
    {"[[\012{\042c\042:1.5,\042a\042:[ ],\042a\042:false}-],\042b b\303\251\042,[4585]]", 48u, 0u},
    {":\042}b0\042", 6u, 0u},
    {"[26+54,3920]", 12u, 0u},
    {",\042ba{\042", 6u, 0u},
    {"\042]", 2u, 0u},
    {"\042\0420b}]\042", 7u, 0u},
    {"\042b }b:", 6u, 0u},
    {"E\042b }b:", 7u, 0u},
    {"00", 2u, 0u},
    {"\001[\011true\011]", 9u, 0u},
    {"[\011tr+e\011]", 8u, 0u},
    {"{\011\042a\042\011.0.0.", 11u, 0u},
    {"t\011\042a\042\011:0.0}", 11u, 0u},
    {"{,\012}", 4u, 0u},
    {"{\012{}", 4u, 0u},
    {"\042699", 4u, 0u},
    {"fase", 4u, 0u},
    {"f\001a\042lse", 7u, 0u},
    {"{\042a\042:3222,\042b\042:\042:0,}", 19u, 0u},
    {"[,\015\012\042a\042\015\012:true,\015\012\042b\042\015\012:\0420{}a:\042,\015\012\042a\042\015\012:false}]", 46u, 0u},
    {"46-8+", 5u, 0u},
    {"3-25", 4u, 0u},
    {",625", 4u, 0u},
    {"{ \042a\042 :{ \042b\042 :null}, \042a\042 :{\042c\0422752}}", 36u, 0u},
    {"20:08", 5u, 0u},
    {"2,08:", 5u, 0u},
    {"}0}", 3u, 0u},
    {"0+", 2u, 0u},
    {"fal1e", 5u, 0u},
    {"fel-e", 5u, 0u},
    {"04", 2u, 0u},
    {".74", 3u, 0u},
    {"\042}},0", 5u, 0u},
    {"{\042\042c\042\012:\0420{\042}", 12u, 0u},
    {"nul[", 4u, 0u},
    {"483e", 4u, 0u},
    {"-00", 3u, 0u},
    {"[}", 2u, 0u},
    {"[]0", 3u, 0u},
    {"{\042a\042:\042:\042,\042a\042:[\015\012[\0122192,\012null,\01249t8\012]\0150\012]}", 41u, 0u},
    {"{\042a\001\042:\042 :\042,\042a\042:[\015\012[\0122192,\012null,\012498\012]\015\012]}", 41u, 0u},
    {"fale", 4u, 0u},
    {"flse", 4u, 0u},
    {"-2.25e3\001", 8u, 0u},
    {"E2.25e3", 7u, 0u},
    {"{\011}\042c\042\011:\042,:{b[\042,\011\042a\042\011:2975,\011\042a\042\011:-2.25e3}", 41u, 0u},
    {"nu}l", 4u, 0u},
    {"n,llE", 5u, 0u},
    {"1E+", 3u, 0u},
    {"1E+[2", 5u, 0u},
    {"625,", 4u, 0u},
    {"[ {]\042c\042\011:{\042a\042:\042\042,\042-b\042:0}}, 7e-1, [\042b,[b,\042,{\012}] ]", 48u, 0u},
    {"[ {\011\042c\042\011:{\042a\042:\042\042,\042b\042:0}}, 7e-1, :\042b,[b,\042,{\012}] ]", 47u, 0u},
    {"{\011\042c\042\011:{\012,a\042\012:[\0123546\012],\012\042b\042\012:false,\012\042b\042\012:26}}", 45u, 0u},
    {"{\011\042c\042\011:{\012\042a\042\012:[\0123546\012],\012\042b\042\012:false,\012b\042\012:26}}", 44u, 0u},
    {"trtue", 5u, 0u},
    {"tue.", 4u, 0u},
    {".5 ", 3u, 0u},
    {"1.5[", 4u, 0u},
    {"21}9", 4u, 0u},
    {"218-9", 5u, 0u},
    {"7e1E", 4u, 0u},
    {"7e-", 3u, 0u},
    {"[ \042]\042, {\012\042b\042\012:[3274]} \001]", 24u, 0u},
    {"}{a{[\042", 6u, 0u},
    {"nul-", 4u, 0u},
    {"nu}ll", 5u, 0u},
    {": b\042", 4u, 0u},
    {"{{\012}", 4u, 0u},
    {"{E-}", 4u, 0u},
    {"{\011\042c\042\011:{},\011\042b\042\011{\011\042a\042\011:120,\011\042b\042\011:1E+2,\011a\042\011:\042 }]}b\042},\011\042c\042\011:[]}", 60u, 0u},
    {"\042], \0420", 6u, 0u},
    {"}E], \042", 6u, 0u},
    {"\042\303\2510 []\042.", 9u, 0u},
    {"0\042\303\251 [.\042", 8u, 0u},
    {"[\012{\015\012\042b\042\015\012:{\012\042c\042\012:\042[\042,\012\042c\042\012:{.}},\0123603\012]", 40u, 0u},
    {"[\012{\015\012\042b\042\015\012:{\012\042c\042\012:\042[\042,\012\042c\042\012:{}}-,\0123603\012]", 40u, 0u},
    {".0", 2u, 0u},
    {"[0", 2u, 0u},
    {"[ {", 3u, 0u},
    {"{\042a\042:{ t\042b\042 :\042,\042, \042c\042 :4015}}", 29u, 0u},
    {"{\042a\042:{t \042b\042 :\042,\042, \042c\042 :4015}}", 29u, 0u},
    {"t.rue", 5u, 0u},
    {"tre", 3u, 0u},
    {"0.:0", 4u, 0u},
    {"0.0\042", 4u, 0u},
    {"[\042]bba[\042,]", 10u, 0u},
    {"[\012f]lse,\012\042b}:\042,\0123413\012]", 22u, 0u},
    {"{\0110b\042\011:\042aab0]\042,\011\042b\042\011:false,\011\042b\042\011:{\042tb\042:\042,\042,\042b\042:\042b0\042}}", 53u, 0u},
    {"{\011\042b\042\011:\042aab0]\042,\011\042b\042\011:false,\011\042b\042\011:{\042b\042:\042,\042,b\042:\042b0\042}}", 51u, 0u},
    {"f0als", 5u, 0u},
    {"\042lse", 4u, 0u},
    {"{\015\012\042c\042\015\012:-0,\015\012\042b\042\015\012:{\042b\042:2594,\042c\042{}}}", 37u, 0u},
    {"[\001 ]", 4u, 0u},
    {"[ ,", 3u, 0u},
    {"\0120\012]", 4u, 0u},
    {"[\0120\012]\001", 6u, 0u},
    {"{\015\012\042a\042\015\012:[\042\042,false],\015\012\042a\042\015\012:{0\012},\015\012\042b\042\015\012:\042[ {\042}", 47u, 0u},
    {"{\015\012\042a\042\015\012:[\042\042,false],\015\012\042a\042\015\012:{\012},\015\012\042b\042\015\012:E\042[ {\042}", 47u, 0u},
    {"\042 0\0420", 5u, 0u},
    {"\042\042 -0\042", 6u, 0u},
    {":null", 5u, 0u},
    {".ull-", 5u, 0u},
    {"nu]ll]", 6u, 0u},
    {"n-\042ll", 5u, 0u},
    {"[\015\0120\0420\015\012]", 9u, 0u},
    {"[\015\0120.}0\015-\012]", 11u, 0u},
    {"\042,0:", 4u, 0u},
    {"[\015\0121048,,\015\012{\012\042b\042\012:[ ]},\015\0124434\015\012]", 32u, 0u},
    {"[\015\0121.048+\015\012{\012\042b\042\012:[ ]},\015\0124434\015\012]", 32u, 0u},
    {"1\042b ,\042", 6u, 0u},
    {"{\042a\042:[\015\0120,\015\012[4781,{\012}t]\015\012],\042b\042:[{\012},,165],\042c\042:null}", 51u, 0u},
    {"{\042a\042:[\015\0120,\015\012[4781,{\012}+]\015\012],\042b\042:[{\012},165],\042c\042:null}", 50u, 0u},
    {"79[", 3u, 0u},
    {"5t79", 4u, 0u},
    {"\042}-", 3u, 0u},
    {"[{},f\012a[lse,\042\042]", 15u, 0u},
    {"[{},fals,\042\042]", 12u, 0u},
    {"{]]", 3u, 0u},
    {"[", 1u, 0u},
    {"{\042b\042:true,\042b\042:[],\042\042a\042:\042}{\042}", 27u, 0u},
    {"{\042b\042:tue,\042b\042:[],\042a\042:\042}{\042}", 25u, 0u},
    {"e0]\303\251,a\042", 8u, 0u},
    {"[[ []+ ]]", 9u, 0u},
    {"[[ []][", 7u, 0u},
};

// a string in its quotes, with its bytes, or with those before the fault
static const StringCase s_strings[] = {
    {"\042\042", "", 1},
    {"\042abc\042", "abc", 1},
    {"\042\134n\134t\134r\134b\134f\134\042\134\134\134/\042", "\012\011\015\010\014\042\134/", 1},
    {"\042a\134u0041b\042", "aAb", 1},
    {"\042\134u00e9\042", "\303\251", 1},
    {"\042\134u20AC\134u20ac\042", "\342\202\254\342\202\254", 1},
    {"\042\134ud83d\134ude00!\042", "\360\237\230\200!", 1},
    {"\042\303\251\342\202\254\134u0001\042", "\303\251\342\202\254\001", 1},
    {"\042tail\134\134\042", "tail\134", 1},
    {"\042\134uFFFF\042", "\357\277\277", 1},
    {"\042\134ud7ff\134ue000\042", "\355\237\277\356\200\200", 1},
    {"\042\134x\042", "", 0},
    {"\042\134u12\042", "", 0},
    {"\042\134u12g4\042", "", 0},
    {"\042\134ud83d\042", "", 0},
    {"\042\134ud83dabcdefg\042", "", 0},
    {"\042\134ud83d\134nabcdefg\042", "", 0},
    {"\042\134ud83d\134u0041\042", "", 0},
    {"\042\134ude00\042", "", 0},
    {"\042\134u0000\042", "", 0},
    {"\042\134ud83d\134ude\042", "", 0},
    {"\042ab\134q\042", "ab", 0},
};

static CfgJsonToken s_tokens[TOKENS];
static CfgJsonParse s_parse;

// the text of `text` parsed as a .cfg, which has integers alone
static int parsed(const char *text)
{
    return cfg_json_parse(text, CLI_UNITY_LENGTH(text), s_tokens, TOKENS, &s_parse);
}

void setUp(void)
{
}

void tearDown(void)
{
}

void test_a_text_parses_where_the_judge_takes_it(void)
{
    for (unsigned int each = 0u; each < COUNT_OF(s_texts); each += 1u)
    {
        const TextCase *const item = &s_texts[each];
        const int read = cfg_json_parse_metadata(item->text, item->length, s_tokens, TOKENS, &s_parse);
        TEST_ASSERT_EQUAL_INT_MESSAGE((item->tokens != 0u) ? 1 : 0, read, item->text);
        // the count before a parse is the count of the parse, and it is never under it
        const unsigned int most = cfg_json_tokens_counted(item->text, item->length);
        if (read)
        {
            TEST_ASSERT_EQUAL_UINT_MESSAGE(item->tokens, s_parse.tokens, item->text);
            TEST_ASSERT_EQUAL_UINT_MESSAGE(item->tokens, most, item->text);
            TEST_ASSERT_NULL(s_parse.reason);
            // the first token has the whole value, and a table of exactly its tokens is enough
            TEST_ASSERT_EQUAL_UINT(item->tokens, s_tokens[0].next);
            TEST_ASSERT_EQUAL_INT(1, cfg_json_parse_nested(item->text, item->length, s_tokens, most, &s_parse));
            TEST_ASSERT_EQUAL_INT(0, cfg_json_parse_metadata(item->text, item->length, s_tokens, most - 1u, &s_parse));
        }
        else
        {
            TEST_ASSERT_TRUE_MESSAGE(s_parse.tokens <= most, item->text);
            TEST_ASSERT_NOT_NULL(s_parse.reason);
            TEST_ASSERT_TRUE((s_parse.line >= 1u) && (s_parse.column >= 1u));
        }
    }
}

void test_a_fault_has_its_reason_and_its_place(void)
{
    static const struct
    {
        const char *text;
        const char *reason;
        unsigned int line;
        unsigned int column;
    } s_faults[] = {{"", "the text ends inside a value", 1u, 1u},
                    {"[1,\n 2", "the text ends inside a value", 2u, 3u},
                    {"[1.5]", "a number that is not an integer; a .cfg takes integers only", 1u, 3u},
                    {"[2e3]", "a number that is not an integer; a .cfg takes integers only", 1u, 3u},
                    {"[-]", "a number with no digits", 1u, 3u},
                    {"-", "a number with no digits", 1u, 2u},
                    {"[1 2]", "a value with no comma or close after it", 1u, 4u},
                    {"[1,]", "a close where a value or a name must come", 1u, 4u},
                    {"{\"a\":}", "a close where a value or a name must come", 1u, 6u},
                    {"{\"a\" 1}", "a name with no colon after it", 1u, 6u},
                    {"{\"a\"", "a name with no colon after it", 1u, 5u},
                    {"{1:2}", "a member with no quoted name", 1u, 2u},
                    {"\"abc", "a string that never closes", 1u, 5u},
                    {"\"abc\\", "a string that never closes", 1u, 6u},
                    {"{\"a", "a string that never closes", 1u, 4u},
                    {"\"a\tb\"", "a control character inside a string", 1u, 3u},
                    {"tru", "a value the scheme does not know", 1u, 1u},
                    {"[\n\n?]", "a value the scheme does not know", 3u, 1u},
                    {"1 1", "text after the value", 1u, 3u}};
    for (unsigned int each = 0u; each < COUNT_OF(s_faults); each += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, parsed(s_faults[each].text), s_faults[each].text);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(s_faults[each].reason, s_parse.reason, s_faults[each].text);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_faults[each].line, (unsigned int)s_parse.line, s_faults[each].text);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_faults[each].column, (unsigned int)s_parse.column, s_faults[each].text);
    }
    // the byte 0 is a control character too
    TEST_ASSERT_EQUAL_INT(0, cfg_json_parse("\"a\0b\"", 5u, s_tokens, TOKENS, &s_parse));
    TEST_ASSERT_EQUAL_STRING("a control character inside a string", s_parse.reason);
    // no table at all
    TEST_ASSERT_EQUAL_INT(0, cfg_json_parse("1", 1u, EMBED_NULL, TOKENS, &s_parse));
    TEST_ASSERT_EQUAL_STRING("more tokens than the reader supports", s_parse.reason);
}

void test_the_levels_have_a_bound_that_a_nested_read_does_not_have(void)
{
    char text[2u * (CFG_JSON_DEPTH + 1u)];
    memor.set(&(MemoriaCfg){.dst = text, .val = '[', .bytes = sizeof(text)});
    memor.set(&(MemoriaCfg){.dst = text + CFG_JSON_DEPTH + 1u, .val = ']', .bytes = CFG_JSON_DEPTH + 1u});
    TEST_ASSERT_EQUAL_INT(1, cfg_json_parse(text + 1u, 2u * CFG_JSON_DEPTH, s_tokens, TOKENS, &s_parse));
    TEST_ASSERT_EQUAL_INT(0, cfg_json_parse(text, sizeof(text), s_tokens, TOKENS, &s_parse));
    TEST_ASSERT_EQUAL_STRING("nesting deeper than a .cfg may go", s_parse.reason);
    TEST_ASSERT_EQUAL_INT(1, cfg_json_parse_nested(text, sizeof(text), s_tokens, TOKENS, &s_parse));
    TEST_ASSERT_EQUAL_UINT(CFG_JSON_DEPTH + 1u, s_parse.tokens);
}

void test_a_string_gives_its_bytes(void)
{
    for (unsigned int each = 0u; each < COUNT_OF(s_strings); each += 1u)
    {
        const StringCase *const item = &s_strings[each];
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, parsed(item->text), item->text);
        char out[64];
        TEST_ASSERT_EQUAL_INT_MESSAGE(item->reads, cfg_json_string(item->text, &s_tokens[0], out, sizeof(out)), item->text);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(item->want, out, item->text);
        // a room of exactly the bytes and their terminator is enough, and one less is not. The byte after it stays
        const unsigned int bytes = CLI_UNITY_LENGTH(item->want);
        for (unsigned int less = 0u; item->reads && (less < 2u) && (less <= bytes); less += 1u)
        {
            const unsigned int room = bytes + 1u - less;
            memor.set(&(MemoriaCfg){.dst = out, .val = 0x5A, .bytes = sizeof(out)});
            TEST_ASSERT_EQUAL_INT_MESSAGE((less == 0u) ? 1 : 0, cfg_json_string(item->text, &s_tokens[0], out, room), item->text);
            TEST_ASSERT_EQUAL_INT(0x5A, out[room]);
            TEST_ASSERT_TRUE(CLI_UNITY_LENGTH(out) < room);
        }
    }
    // no room at all, and a token that is no string
    char out[2] = {'a', 'b'};
    TEST_ASSERT_EQUAL_INT(1, parsed("\"abc\""));
    TEST_ASSERT_EQUAL_INT(0, cfg_json_string("\"abc\"", &s_tokens[0], out, 0u));
    TEST_ASSERT_EQUAL_INT('a', out[0]);
    TEST_ASSERT_EQUAL_INT(1, parsed("12"));
    TEST_ASSERT_EQUAL_INT(0, cfg_json_string("12", &s_tokens[0], out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("", out);
}

void test_a_number_with_no_sign_stays_inside_64_bits(void)
{
    static const struct
    {
        const char *text;
        int reads;
        unsigned long long value;
    } s_numbers[] = {{"0", 1, 0ULL}, {"18446744073709551615", 1, ~0ULL}, {"18446744073709551616", 0, 0ULL},
                     {"99999999999999999999", 0, 0ULL}, {"-1", 0, 0ULL}, {"\"1\"", 0, 0ULL}};
    for (unsigned int each = 0u; each < COUNT_OF(s_numbers); each += 1u)
    {
        unsigned long long value = 0ULL;
        TEST_ASSERT_EQUAL_INT(1, parsed(s_numbers[each].text));
        TEST_ASSERT_EQUAL_INT_MESSAGE(s_numbers[each].reads, cfg_json_unsigned(s_numbers[each].text, &s_tokens[0], &value),
                                      s_numbers[each].text);
        TEST_ASSERT_TRUE(!s_numbers[each].reads || (value == s_numbers[each].value));
    }
}

void test_an_object_gives_the_member_of_a_name(void)
{
    static const char s_text[] = "{\"one\": [1, {\"two\": 9}], \"two\": 22, \"on\": 3, \"two\": 23}";
    TEST_ASSERT_EQUAL_INT(1, parsed(s_text));
    TEST_ASSERT_EQUAL_UINT(4u, s_tokens[0].count);
    const unsigned int one = cfg_json_member(s_text, s_tokens, 0u, "one");
    TEST_ASSERT_EQUAL_INT(CFG_JSON_ARRAY, s_tokens[one].type);
    TEST_ASSERT_EQUAL_UINT(2u, s_tokens[one].count);
    // where two members have one name, the last one comes
    unsigned long long value = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, cfg_json_unsigned(s_text, &s_tokens[cfg_json_member(s_text, s_tokens, 0u, "two")], &value));
    TEST_ASSERT_EQUAL_UINT64(23ULL, value);
    TEST_ASSERT_EQUAL_UINT(0u, cfg_json_member(s_text, s_tokens, 0u, "o"));
    // an array has no member
    TEST_ASSERT_EQUAL_UINT(0u, cfg_json_member(s_text, s_tokens, one, "one"));
    TEST_ASSERT_EQUAL_INT(0, cfg_json_names(s_text, &s_tokens[one], "one"));
}
