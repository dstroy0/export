// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_zone.c: the cases of the reader of zone files (includes/platform/posix/posix_zone.c). The module zoneinfo of
// Python judges each offset: it reads the same bytes at the same moments. It counts the day of the form n from 1, where
// POSIX and glibc count it from 0. It thus judges that form by a rule with the next day. The suite includes the source for
// its static calls
#include "platform/platform.h"
#include "utils/test/support/suite.h"
#if !defined(_WIN32)
#include "platform/posix/posix_zone.c"

#define COUNT_OF(items) ((unsigned int)(sizeof(items) / sizeof((items)[0])))

// a moment in seconds since 1970, and the offset east of Greenwich at that moment
typedef struct
{
    embed_i64 seconds;
    embed_i64 offset;
} ZonePoint;

typedef struct
{
    const char *name;
    const unsigned char *bytes;
    embed_word count;
    const ZonePoint *points;
    unsigned int point_count;
} ZoneFile;

static const unsigned char s_file_north[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 255u, 255u, 255u, 255u, 136u, 202u,
    108u, 0u, 0u, 0u, 0u, 0u, 94u, 100u, 222u, 64u, 0u, 0u, 0u, 0u, 95u, 158u, 78u, 224u, 0u, 1u, 0u, 255u, 255u,
    185u, 176u, 0u, 0u, 255u, 255u, 199u, 192u, 1u, 4u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 69u, 83u, 84u,
    53u, 69u, 68u, 84u, 44u, 77u, 51u, 46u, 50u, 46u, 48u, 44u, 77u, 49u, 49u, 46u, 49u, 46u, 48u, 10u,
};

static const ZonePoint s_points_north[] = {
    {-2208988800LL, -18000LL},
    {-2000000001LL, -18000LL},
    {-2000000000LL, -18000LL},
    {-1999999999LL, -18000LL},
    {0LL, -18000LL},
    {1LL, -18000LL},
    {1577836799LL, -18000LL},
    {1577836800LL, -18000LL},
    {1583668799LL, -18000LL},
    {1583668800LL, -14400LL},
    {1583668801LL, -14400LL},
    {1604210399LL, -14400LL},
    {1604210400LL, -18000LL},
    {1604210401LL, -18000LL},
    {1678604399LL, -18000LL},
    {1678604400LL, -14400LL},
    {1699163999LL, -14400LL},
    {1699164000LL, -18000LL},
    {1710053999LL, -18000LL},
    {1710054000LL, -14400LL},
    {1730613599LL, -14400LL},
    {1730613600LL, -18000LL},
    {1741503599LL, -18000LL},
    {1741503600LL, -14400LL},
    {1762063199LL, -14400LL},
    {1762063200LL, -18000LL},
    {1772953199LL, -18000LL},
    {1772953200LL, -14400LL},
    {1793512799LL, -14400LL},
    {1793512800LL, -18000LL},
    {1805007599LL, -18000LL},
    {1805007600LL, -14400LL},
    {1825567199LL, -14400LL},
    {1825567200LL, -18000LL},
    {1836457199LL, -18000LL},
    {1836457200LL, -14400LL},
    {1857016799LL, -14400LL},
    {1857016800LL, -18000LL},
    {4108690799LL, -18000LL},
    {4108690800LL, -14400LL},
    {4129250399LL, -14400LL},
    {4129250400LL, -18000LL},
    {13575625199LL, -18000LL},
    {13575625200LL, -14400LL},
    {13596184799LL, -14400LL},
    {13596184800LL, -18000LL},
};

static const unsigned char s_file_south[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 255u, 255u, 255u, 255u, 255u, 255u,
    252u, 24u, 0u, 0u, 0u, 0u, 94u, 136u, 175u, 0u, 1u, 0u, 0u, 0u, 140u, 160u, 0u, 0u, 0u, 0u, 154u, 176u, 1u, 4u,
    65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 69u, 83u, 84u, 45u, 49u, 48u, 65u, 69u, 68u, 84u, 44u, 77u, 49u,
    48u, 46u, 49u, 46u, 48u, 44u, 77u, 52u, 46u, 49u, 46u, 48u, 47u, 51u, 10u,
};

static const ZonePoint s_points_south[] = {
    {-2208988800LL, 36000LL},
    {-1001LL, 36000LL},
    {-1000LL, 39600LL},
    {-999LL, 39600LL},
    {0LL, 39600LL},
    {1LL, 39600LL},
    {1577836799LL, 39600LL},
    {1577836800LL, 39600LL},
    {1586015999LL, 39600LL},
    {1586016000LL, 36000LL},
    {1586016001LL, 36000LL},
    {1680364799LL, 39600LL},
    {1680364800LL, 36000LL},
    {1696089599LL, 36000LL},
    {1696089600LL, 39600LL},
    {1712419199LL, 39600LL},
    {1712419200LL, 36000LL},
    {1728143999LL, 36000LL},
    {1728144000LL, 39600LL},
    {1743868799LL, 39600LL},
    {1743868800LL, 36000LL},
    {1759593599LL, 36000LL},
    {1759593600LL, 39600LL},
    {1775318399LL, 39600LL},
    {1775318400LL, 36000LL},
    {1791043199LL, 36000LL},
    {1791043200LL, 39600LL},
    {1806767999LL, 39600LL},
    {1806768000LL, 36000LL},
    {1822492799LL, 36000LL},
    {1822492800LL, 39600LL},
    {1838217599LL, 39600LL},
    {1838217600LL, 36000LL},
    {1853942399LL, 36000LL},
    {1853942400LL, 39600LL},
    {4110451199LL, 39600LL},
    {4110451200LL, 36000LL},
    {4126175999LL, 36000LL},
    {4126176000LL, 39600LL},
    {13577385599LL, 39600LL},
    {13577385600LL, 36000LL},
    {13593110399LL, 36000LL},
    {13593110400LL, 39600LL},
};

static const unsigned char s_file_summer_before[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    1u, 0u, 0u, 14u, 16u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 4u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 73u, 83u, 84u,
    45u, 49u, 71u, 77u, 84u, 48u, 44u, 77u, 49u, 48u, 46u, 53u, 46u, 48u, 44u, 77u, 51u, 46u, 53u, 46u, 48u, 47u,
    49u, 10u,
};

static const ZonePoint s_points_summer_before[] = {
    {-2208988800LL, 3600LL},
    {0LL, 3600LL},
    {1LL, 3600LL},
    {1577836799LL, 3600LL},
    {1577836800LL, 0LL},
    {1577836801LL, 0LL},
    {1679792399LL, 0LL},
    {1679792400LL, 3600LL},
    {1698541199LL, 3600LL},
    {1698541200LL, 0LL},
    {1711846799LL, 0LL},
    {1711846800LL, 3600LL},
    {1729990799LL, 3600LL},
    {1729990800LL, 0LL},
    {1743296399LL, 0LL},
    {1743296400LL, 3600LL},
    {1761440399LL, 3600LL},
    {1761440400LL, 0LL},
    {1774745999LL, 0LL},
    {1774746000LL, 3600LL},
    {1792889999LL, 3600LL},
    {1792890000LL, 0LL},
    {1806195599LL, 0LL},
    {1806195600LL, 3600LL},
    {1824944399LL, 3600LL},
    {1824944400LL, 0LL},
    {1837645199LL, 0LL},
    {1837645200LL, 3600LL},
    {1856393999LL, 3600LL},
    {1856394000LL, 0LL},
    {4109878799LL, 0LL},
    {4109878800LL, 3600LL},
    {4128627599LL, 3600LL},
    {4128627600LL, 0LL},
    {13576813199LL, 0LL},
    {13576813200LL, 3600LL},
    {13595561999LL, 3600LL},
    {13595562000LL, 0LL},
};

static const unsigned char s_file_no_summer[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 0u, 0u, 49u, 56u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 60u, 43u, 48u, 51u, 51u, 48u, 62u, 45u,
    51u, 58u, 51u, 48u, 10u,
};

static const ZonePoint s_points_no_summer[] = {
    {-2208988800LL, 12600LL},
    {0LL, 12600LL},
    {1LL, 12600LL},
    {1577836799LL, 12600LL},
    {1577836800LL, 12600LL},
    {1577836801LL, 12600LL},
};

static const unsigned char s_file_time_below_zero[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 255u, 255u, 227u, 224u, 0u, 0u, 255u, 255u, 241u, 240u, 1u, 4u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u,
    60u, 45u, 48u, 50u, 62u, 50u, 60u, 45u, 48u, 49u, 62u, 44u, 77u, 51u, 46u, 53u, 46u, 48u, 47u, 45u, 49u, 44u,
    77u, 49u, 48u, 46u, 53u, 46u, 48u, 47u, 48u, 10u,
};

static const ZonePoint s_points_time_below_zero[] = {
    {-2208988800LL, -7200LL},
    {0LL, -7200LL},
    {1LL, -7200LL},
    {1577836799LL, -7200LL},
    {1577836800LL, -7200LL},
    {1577836801LL, -7200LL},
    {1679792399LL, -7200LL},
    {1679792400LL, -3600LL},
    {1698541199LL, -3600LL},
    {1698541200LL, -7200LL},
    {1711846799LL, -7200LL},
    {1711846800LL, -3600LL},
    {1729990799LL, -3600LL},
    {1729990800LL, -7200LL},
    {1743296399LL, -7200LL},
    {1743296400LL, -3600LL},
    {1761440399LL, -3600LL},
    {1761440400LL, -7200LL},
    {1774745999LL, -7200LL},
    {1774746000LL, -3600LL},
    {1792889999LL, -3600LL},
    {1792890000LL, -7200LL},
    {1806195599LL, -7200LL},
    {1806195600LL, -3600LL},
    {1824944399LL, -3600LL},
    {1824944400LL, -7200LL},
    {1837645199LL, -7200LL},
    {1837645200LL, -3600LL},
    {1856393999LL, -3600LL},
    {1856394000LL, -7200LL},
    {4109878799LL, -7200LL},
    {4109878800LL, -3600LL},
    {4128627599LL, -3600LL},
    {4128627600LL, -7200LL},
    {13576813199LL, -7200LL},
    {13576813200LL, -3600LL},
    {13595561999LL, -3600LL},
    {13595562000LL, -7200LL},
};

static const unsigned char s_file_day_with_no_leap[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 255u, 255u, 213u, 208u, 0u, 0u, 255u, 255u, 227u, 224u, 1u, 4u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u,
    65u, 65u, 65u, 51u, 66u, 66u, 66u, 44u, 74u, 54u, 48u, 47u, 50u, 44u, 74u, 51u, 48u, 48u, 47u, 50u, 10u,
};

static const ZonePoint s_points_day_with_no_leap[] = {
    {-2208988800LL, -10800LL},
    {0LL, -10800LL},
    {1LL, -10800LL},
    {1577836799LL, -10800LL},
    {1577836800LL, -10800LL},
    {1577836801LL, -10800LL},
    {1677646799LL, -10800LL},
    {1677646800LL, -7200LL},
    {1698379199LL, -7200LL},
    {1698379200LL, -10800LL},
    {1709269199LL, -10800LL},
    {1709269200LL, -7200LL},
    {1730001599LL, -7200LL},
    {1730001600LL, -10800LL},
    {1740805199LL, -10800LL},
    {1740805200LL, -7200LL},
    {1761537599LL, -7200LL},
    {1761537600LL, -10800LL},
    {1772341199LL, -10800LL},
    {1772341200LL, -7200LL},
    {1793073599LL, -7200LL},
    {1793073600LL, -10800LL},
    {1803877199LL, -10800LL},
    {1803877200LL, -7200LL},
    {1824609599LL, -7200LL},
    {1824609600LL, -10800LL},
    {1835499599LL, -10800LL},
    {1835499600LL, -7200LL},
    {1856231999LL, -7200LL},
    {1856232000LL, -10800LL},
    {4107560399LL, -10800LL},
    {4107560400LL, -7200LL},
    {4128292799LL, -7200LL},
    {4128292800LL, -10800LL},
    {13574667599LL, -10800LL},
    {13574667600LL, -7200LL},
    {13595399999LL, -7200LL},
    {13595400000LL, -10800LL},
};

static const unsigned char s_file_day_from_zero[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 255u, 255u, 213u, 208u, 0u, 0u, 255u, 255u, 227u, 224u, 1u, 4u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u,
    65u, 65u, 65u, 51u, 66u, 66u, 66u, 44u, 53u, 57u, 47u, 50u, 44u, 50u, 57u, 57u, 47u, 51u, 58u, 51u, 48u, 58u,
    49u, 53u, 10u,
};

static const ZonePoint s_points_day_from_zero[] = {
    {-2208988800LL, -10800LL},
    {0LL, -10800LL},
    {1LL, -10800LL},
    {1577836799LL, -10800LL},
    {1577836800LL, -10800LL},
    {1577836801LL, -10800LL},
    {1677646799LL, -10800LL},
    {1677646800LL, -7200LL},
    {1698384614LL, -7200LL},
    {1698384615LL, -10800LL},
    {1709182799LL, -10800LL},
    {1709182800LL, -7200LL},
    {1729920614LL, -7200LL},
    {1729920615LL, -10800LL},
    {1740805199LL, -10800LL},
    {1740805200LL, -7200LL},
    {1761543014LL, -7200LL},
    {1761543015LL, -10800LL},
    {1772341199LL, -10800LL},
    {1772341200LL, -7200LL},
    {1793079014LL, -7200LL},
    {1793079015LL, -10800LL},
    {1803877199LL, -10800LL},
    {1803877200LL, -7200LL},
    {1824615014LL, -7200LL},
    {1824615015LL, -10800LL},
    {1835413199LL, -10800LL},
    {1835413200LL, -7200LL},
    {1856151014LL, -7200LL},
    {1856151015LL, -10800LL},
    {4107560399LL, -10800LL},
    {4107560400LL, -7200LL},
    {4128298214LL, -7200LL},
    {4128298215LL, -10800LL},
    {13574581199LL, -10800LL},
    {13574581200LL, -7200LL},
    {13595319014LL, -7200LL},
    {13595319015LL, -10800LL},
};

static const unsigned char s_file_day_before_march[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 255u, 255u, 213u, 208u, 0u, 0u, 255u, 255u, 227u, 224u, 1u, 4u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u,
    65u, 65u, 65u, 51u, 66u, 66u, 66u, 44u, 74u, 52u, 53u, 47u, 50u, 44u, 74u, 51u, 48u, 48u, 47u, 50u, 10u,
};

static const ZonePoint s_points_day_before_march[] = {
    {-2208988800LL, -10800LL},
    {0LL, -10800LL},
    {1LL, -10800LL},
    {1577836799LL, -10800LL},
    {1577836800LL, -10800LL},
    {1577836801LL, -10800LL},
    {1676350799LL, -10800LL},
    {1676350800LL, -7200LL},
    {1698379199LL, -7200LL},
    {1698379200LL, -10800LL},
    {1707886799LL, -10800LL},
    {1707886800LL, -7200LL},
    {1730001599LL, -7200LL},
    {1730001600LL, -10800LL},
    {1739509199LL, -10800LL},
    {1739509200LL, -7200LL},
    {1761537599LL, -7200LL},
    {1761537600LL, -10800LL},
    {1771045199LL, -10800LL},
    {1771045200LL, -7200LL},
    {1793073599LL, -7200LL},
    {1793073600LL, -10800LL},
    {1802581199LL, -10800LL},
    {1802581200LL, -7200LL},
    {1824609599LL, -7200LL},
    {1824609600LL, -10800LL},
    {1834117199LL, -10800LL},
    {1834117200LL, -7200LL},
    {1856231999LL, -7200LL},
    {1856232000LL, -10800LL},
    {4106264399LL, -10800LL},
    {4106264400LL, -7200LL},
    {4128292799LL, -7200LL},
    {4128292800LL, -10800LL},
    {13573285199LL, -10800LL},
    {13573285200LL, -7200LL},
    {13595399999LL, -7200LL},
    {13595400000LL, -10800LL},
};

static const unsigned char s_file_december[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    1u, 0u, 0u, 80u, 230u, 0u, 0u, 0u, 0u, 94u, 246u, 1u, 4u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 88u, 88u,
    88u, 45u, 53u, 58u, 52u, 53u, 58u, 49u, 48u, 89u, 89u, 89u, 45u, 54u, 58u, 52u, 53u, 58u, 49u, 48u, 44u, 77u,
    49u, 50u, 46u, 53u, 46u, 54u, 47u, 49u, 44u, 77u, 49u, 46u, 49u, 46u, 48u, 10u,
};

static const ZonePoint s_points_december[] = {
    {-2208988800LL, 20710LL},
    {0LL, 20710LL},
    {1LL, 20710LL},
    {1577836799LL, 20710LL},
    {1577836800LL, 24310LL},
    {1577836801LL, 24310LL},
    {1703877289LL, 20710LL},
    {1703877290LL, 24310LL},
    {1704568489LL, 24310LL},
    {1704568490LL, 20710LL},
    {1735326889LL, 20710LL},
    {1735326890LL, 24310LL},
    {1736018089LL, 24310LL},
    {1736018090LL, 20710LL},
    {1766776489LL, 20710LL},
    {1766776490LL, 24310LL},
    {1767467689LL, 24310LL},
    {1767467690LL, 20710LL},
    {1798226089LL, 20710LL},
    {1798226090LL, 24310LL},
    {1798917289LL, 24310LL},
    {1798917290LL, 20710LL},
    {1829675689LL, 20710LL},
    {1829675690LL, 24310LL},
    {1830366889LL, 24310LL},
    {1830366890LL, 20710LL},
    {1861730089LL, 20710LL},
    {1861730090LL, 24310LL},
    {4102600489LL, 24310LL},
    {4102600490LL, 20710LL},
    {4133358889LL, 20710LL},
    {4133358890LL, 24310LL},
    {13569534889LL, 24310LL},
    {13569534890LL, 20710LL},
    {13600898089LL, 20710LL},
    {13600898090LL, 24310LL},
};

static const unsigned char s_file_offset_with_plus[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 255u, 255u, 199u, 192u, 0u, 0u, 65u,
    65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 43u, 52u, 10u,
};

static const ZonePoint s_points_offset_with_plus[] = {
    {-2208988800LL, -14400LL},
    {0LL, -14400LL},
    {1LL, -14400LL},
    {1577836799LL, -14400LL},
    {1577836800LL, -14400LL},
};

static const unsigned char s_file_first_version[] = {
    84u, 90u, 105u, 102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 255u, 254u, 121u, 96u, 94u, 11u, 225u,
    0u, 1u, 0u, 0u, 0u, 14u, 16u, 0u, 0u, 0u, 0u, 28u, 32u, 1u, 4u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u,
};

static const ZonePoint s_points_first_version[] = {
    {-200000LL, 3600LL},
    {-100001LL, 3600LL},
    {-100000LL, 7200LL},
    {0LL, 7200LL},
    {1577836799LL, 7200LL},
    {1577836800LL, 3600LL},
    {2000000000LL, 3600LL},
};

static const unsigned char s_left_no_rule[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 10u,
};

static const unsigned char s_left_no_name[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 49u, 50u, 51u, 10u,
};

static const unsigned char s_left_name_alone[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 10u,
};

static const unsigned char s_left_open_name[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 60u, 43u, 48u, 51u, 10u,
};

static const unsigned char s_left_no_second_name[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 51u, 32u, 52u, 10u,
};

static const unsigned char s_left_no_changes[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 51u, 66u, 66u, 66u, 10u,
};

static const unsigned char s_left_no_changes_after_time[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 51u, 66u, 66u, 66u, 50u, 10u,
};

static const unsigned char s_left_one_change[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 51u, 66u, 66u, 66u, 44u, 77u, 51u, 46u, 50u, 46u, 48u, 10u,
};

static const unsigned char s_left_long_rule[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u,
    65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 51u, 10u,
};

static const unsigned char s_left_no_footer[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u,
};

static const unsigned char s_left_other_byte[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 94u, 11u, 225u, 0u, 0u, 1u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 200u, 1u, 4u, 65u, 65u, 65u, 0u,
    66u, 66u, 66u, 0u, 120u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_short[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u,
};

static const unsigned char s_bad_other_name[] = {
    84u, 90u, 105u, 103u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 0u, 0u, 14u, 16u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_no_type[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 0u, 0u, 14u, 16u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_count_past_the_end[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 234u, 96u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u,
    65u, 0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u,
    0u, 0u, 0u, 0u, 14u, 16u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_count_that_wraps[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 255u, 255u, 255u, 255u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u,
    65u, 65u, 0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u,
    225u, 0u, 0u, 0u, 0u, 14u, 16u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_types_that_wrap[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 128u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 0u, 0u, 14u, 16u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_cut_after_the_first_block[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u,
};

static const unsigned char s_bad_cut_in_the_second_header[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u,
};

static const unsigned char s_bad_second_with_another_name[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 88u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 0u, 0u, 14u, 16u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_second_count_that_wraps[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 255u, 255u, 240u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u,
    225u, 0u, 0u, 0u, 0u, 14u, 16u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_second_with_no_type[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 94u, 11u, 225u, 0u,
    0u, 0u, 0u, 14u, 16u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 65u, 65u, 65u, 45u, 49u, 10u,
};

static const unsigned char s_bad_type_past_the_types[] = {
    84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 65u, 65u, 65u,
    0u, 84u, 90u, 105u, 102u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 7u,
    0u, 0u, 0u, 100u, 0u, 0u, 65u, 65u, 65u, 0u, 66u, 66u, 66u, 0u, 10u, 10u,
};

static const ZoneFile s_files[] = {
    {"north", s_file_north, EMBED_SIZEOF(s_file_north), s_points_north, COUNT_OF(s_points_north)},
    {"south", s_file_south, EMBED_SIZEOF(s_file_south), s_points_south, COUNT_OF(s_points_south)},
    {"summer_before", s_file_summer_before, EMBED_SIZEOF(s_file_summer_before), s_points_summer_before, COUNT_OF(s_points_summer_before)},
    {"no_summer", s_file_no_summer, EMBED_SIZEOF(s_file_no_summer), s_points_no_summer, COUNT_OF(s_points_no_summer)},
    {"time_below_zero", s_file_time_below_zero, EMBED_SIZEOF(s_file_time_below_zero), s_points_time_below_zero, COUNT_OF(s_points_time_below_zero)},
    {"day_with_no_leap", s_file_day_with_no_leap, EMBED_SIZEOF(s_file_day_with_no_leap), s_points_day_with_no_leap, COUNT_OF(s_points_day_with_no_leap)},
    {"day_from_zero", s_file_day_from_zero, EMBED_SIZEOF(s_file_day_from_zero), s_points_day_from_zero, COUNT_OF(s_points_day_from_zero)},
    {"day_before_march", s_file_day_before_march, EMBED_SIZEOF(s_file_day_before_march), s_points_day_before_march, COUNT_OF(s_points_day_before_march)},
    {"december", s_file_december, EMBED_SIZEOF(s_file_december), s_points_december, COUNT_OF(s_points_december)},
    {"offset_with_plus", s_file_offset_with_plus, EMBED_SIZEOF(s_file_offset_with_plus), s_points_offset_with_plus, COUNT_OF(s_points_offset_with_plus)},
    {"first_version", s_file_first_version, EMBED_SIZEOF(s_file_first_version), s_points_first_version, COUNT_OF(s_points_first_version)},
};

// files whose rule is none of the form of POSIX, or that have no rule
static const ZoneFile s_left[] = {
    {"no_rule", s_left_no_rule, EMBED_SIZEOF(s_left_no_rule), EMBED_NULL, 0u},
    {"no_name", s_left_no_name, EMBED_SIZEOF(s_left_no_name), EMBED_NULL, 0u},
    {"name_alone", s_left_name_alone, EMBED_SIZEOF(s_left_name_alone), EMBED_NULL, 0u},
    {"open_name", s_left_open_name, EMBED_SIZEOF(s_left_open_name), EMBED_NULL, 0u},
    {"no_second_name", s_left_no_second_name, EMBED_SIZEOF(s_left_no_second_name), EMBED_NULL, 0u},
    {"no_changes", s_left_no_changes, EMBED_SIZEOF(s_left_no_changes), EMBED_NULL, 0u},
    {"no_changes_after_time", s_left_no_changes_after_time, EMBED_SIZEOF(s_left_no_changes_after_time), EMBED_NULL, 0u},
    {"one_change", s_left_one_change, EMBED_SIZEOF(s_left_one_change), EMBED_NULL, 0u},
    {"long_rule", s_left_long_rule, EMBED_SIZEOF(s_left_long_rule), EMBED_NULL, 0u},
    {"no_footer", s_left_no_footer, EMBED_SIZEOF(s_left_no_footer), EMBED_NULL, 0u},
    {"other_byte", s_left_other_byte, EMBED_SIZEOF(s_left_other_byte), EMBED_NULL, 0u},
};

// files that no reader can take
static const ZoneFile s_bad[] = {
    {"short", s_bad_short, EMBED_SIZEOF(s_bad_short), EMBED_NULL, 0u},
    {"other_name", s_bad_other_name, EMBED_SIZEOF(s_bad_other_name), EMBED_NULL, 0u},
    {"no_type", s_bad_no_type, EMBED_SIZEOF(s_bad_no_type), EMBED_NULL, 0u},
    {"count_past_the_end", s_bad_count_past_the_end, EMBED_SIZEOF(s_bad_count_past_the_end), EMBED_NULL, 0u},
    {"count_that_wraps", s_bad_count_that_wraps, EMBED_SIZEOF(s_bad_count_that_wraps), EMBED_NULL, 0u},
    {"types_that_wrap", s_bad_types_that_wrap, EMBED_SIZEOF(s_bad_types_that_wrap), EMBED_NULL, 0u},
    {"cut_after_the_first_block", s_bad_cut_after_the_first_block, EMBED_SIZEOF(s_bad_cut_after_the_first_block), EMBED_NULL, 0u},
    {"cut_in_the_second_header", s_bad_cut_in_the_second_header, EMBED_SIZEOF(s_bad_cut_in_the_second_header), EMBED_NULL, 0u},
    {"second_with_another_name", s_bad_second_with_another_name, EMBED_SIZEOF(s_bad_second_with_another_name), EMBED_NULL, 0u},
    {"second_count_that_wraps", s_bad_second_count_that_wraps, EMBED_SIZEOF(s_bad_second_count_that_wraps), EMBED_NULL, 0u},
    {"second_with_no_type", s_bad_second_with_no_type, EMBED_SIZEOF(s_bad_second_with_no_type), EMBED_NULL, 0u},
    {"type_past_the_types", s_bad_type_past_the_types, EMBED_SIZEOF(s_bad_type_past_the_types), EMBED_NULL, 0u},
};

// days since 1970 and their date
static const struct
{
    embed_i64 days;
    embed_i64 year;
    unsigned int month;
    unsigned int day;
} s_days[] = {
    {-719162LL, 1LL, 1u, 1u},
    {-135081LL, 1600LL, 2u, 29u},
    {-25568LL, 1899LL, 12u, 31u},
    {-25508LL, 1900LL, 3u, 1u},
    {-1LL, 1969LL, 12u, 31u},
    {0LL, 1970LL, 1u, 1u},
    {10956LL, 1999LL, 12u, 31u},
    {11016LL, 2000LL, 2u, 29u},
    {11017LL, 2000LL, 3u, 1u},
    {19782LL, 2024LL, 2u, 29u},
    {20817LL, 2026LL, 12u, 30u},
    {47540LL, 2100LL, 2u, 28u},
    {47541LL, 2100LL, 3u, 1u},
    {2932896LL, 9999LL, 12u, 31u},
};

// the bytes of a file at the end of a page, with no page after it that a read can touch
static const unsigned char *at_the_end(const ZoneFile *file)
{
    const embed_word page = kernel_page_bytes();
    static unsigned char *s_pages;
    if (s_pages == EMBED_NULL)
    {
        // Explicit cast takes the pages of the system as bytes
        s_pages = (unsigned char *)kernel_mmap(EMBED_NULL, page * 2u, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                               KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
        TEST_ASSERT_TRUE((void *)s_pages != KERNEL_MAP_FAILED);
        TEST_ASSERT_EQUAL_INT(0, kernel_munmap(s_pages + page, page));
    }
    TEST_ASSERT_TRUE(file->count <= page);
    unsigned char *const at = s_pages + (page - file->count);
    memor.cpy(&(MemoriaCfg){.dst = at, .src = file->bytes, .bytes = file->count});
    return at;
}
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_each_moment_has_the_offset_that_zoneinfo_gives(void)
{
#if !defined(_WIN32)
    for (unsigned int each = 0u; each < COUNT_OF(s_files); each += 1u)
    {
        const ZoneFile *const file = &s_files[each];
        const unsigned char *const bytes = at_the_end(file);
        for (unsigned int at = 0u; at < file->point_count; at += 1u)
        {
            embed_i64 offset = -1LL;
            TEST_ASSERT_EQUAL_INT_MESSAGE(1, zone_file_offset(bytes, file->count, file->points[at].seconds, &offset),
                                          file->name);
            TEST_ASSERT_EQUAL_INT64_MESSAGE(file->points[at].offset, offset, file->name);
        }
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_file_with_no_rule_keeps_its_last_change(void)
{
#if !defined(_WIN32)
    for (unsigned int each = 0u; each < COUNT_OF(s_left); each += 1u)
    {
        embed_i64 offset = -1LL;
        const unsigned char *const bytes = at_the_end(&s_left[each]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, zone_file_offset(bytes, s_left[each].count, 1700000000LL, &offset),
                                      s_left[each].name);
        TEST_ASSERT_EQUAL_INT64_MESSAGE(200LL, offset, s_left[each].name);
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_damaged_file_gives_no_offset_and_no_read_past_it(void)
{
#if !defined(_WIN32)
    for (unsigned int each = 0u; each < COUNT_OF(s_bad); each += 1u)
    {
        embed_i64 offset = -1LL;
        const unsigned char *const bytes = at_the_end(&s_bad[each]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, zone_file_offset(bytes, s_bad[each].count, 1700000000LL, &offset),
                                      s_bad[each].name);
    }
    // each length of a whole file reads inside it, and the bytes after the cut are not there
    for (embed_word count = 0u; count < s_files[0].count; count += 1u)
    {
        ZoneFile cut = s_files[0];
        cut.count = count;
        embed_i64 offset = -1LL;
        (void)zone_file_offset(at_the_end(&cut), count, 1700000000LL, &offset);
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_day_has_its_date_and_a_date_its_day(void)
{
#if !defined(_WIN32)
    for (unsigned int each = 0u; each < COUNT_OF(s_days); each += 1u)
    {
        embed_i64 year = 0LL;
        unsigned int month = 0u;
        unsigned int day = 0u;
        zone_date_of(s_days[each].days, &year, &month, &day);
        TEST_ASSERT_EQUAL_INT64(s_days[each].year, year);
        TEST_ASSERT_EQUAL_UINT(s_days[each].month, month);
        TEST_ASSERT_EQUAL_UINT(s_days[each].day, day);
        TEST_ASSERT_EQUAL_INT64(s_days[each].days, zone_days_of(year, month, day));
    }
    // years before the first one of the calendar go the same way there and back
    for (embed_i64 days = -1500000LL; days < -700000LL; days += 9973LL)
    {
        embed_i64 year = 0LL;
        unsigned int month = 0u;
        unsigned int day = 0u;
        zone_date_of(days, &year, &month, &day);
        TEST_ASSERT_EQUAL_INT64(days, zone_days_of(year, month, day));
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_the_local_time_is_the_moment_at_the_offset_of_the_system(void)
{
#if !defined(_WIN32)
    static const embed_i64 s_moments[] = {0LL, -1LL, -86400LL, -1000000001LL, 951827696LL, 1700000000LL, 4102444800LL};
    for (unsigned int each = 0u; each < COUNT_OF(s_moments); each += 1u)
    {
        unsigned int local[6] = {0u};
        TEST_ASSERT_EQUAL_INT(0, kernel_local_time(s_moments[each], local));
        TEST_ASSERT_TRUE((local[3] < 24u) && (local[4] < 60u) && (local[5] < 60u));
        const embed_i64 seconds = (zone_days_of((embed_i64)local[0], local[1], local[2]) * ZONE_DAY_SECONDS) +
                                  ((embed_i64)local[3] * 3600LL) + ((embed_i64)local[4] * 60LL) + (embed_i64)local[5];
        // no zone of the world is a day or more from Greenwich
        TEST_ASSERT_TRUE((seconds - s_moments[each]) < ZONE_DAY_SECONDS);
        TEST_ASSERT_TRUE((s_moments[each] - seconds) < ZONE_DAY_SECONDS);
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_file_that_the_platform_does_not_read_gives_the_time_of_greenwich(void)
{
#if !defined(_WIN32)
    static char s_folder[PATH_MAX_LEN];
    static char s_path[PATH_MAX_LEN];
    static unsigned char s_large[ZONE_FILE_BYTES + 1u];
    cli_unity_folder("zone", s_folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "zone", .joined = s_path);
    TEST_ASSERT_EQUAL_INT64(0LL, zone_path_offset(s_path, 1700000000LL));
    // a whole file, a file with bytes past the bound, and a damaged one
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_path, s_left[0].bytes, s_left[0].count));
    TEST_ASSERT_EQUAL_INT64(200LL, zone_path_offset(s_path, 1700000000LL));
    memor.cpy(&(MemoriaCfg){.dst = s_large, .src = s_left[0].bytes, .bytes = s_left[0].count});
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_path, s_large, sizeof(s_large)));
    TEST_ASSERT_EQUAL_INT64(0LL, zone_path_offset(s_path, 1700000000LL));
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_path, s_bad[0].bytes, s_bad[0].count));
    TEST_ASSERT_EQUAL_INT64(0LL, zone_path_offset(s_path, 1700000000LL));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}
