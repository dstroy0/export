// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings_defaults.c: the rings of a program that has none of its own (rings.h). The defaults are in a file of their own,
// since a compiler can fold the call of a weak function of the same file
#include "embed_compiler_directives.h"
#include "embed_types.h"
#include "rings.h"

EMBED_WEAK_DEFAULT(rings_own_part)
EMBED_WEAK unsigned char *EMBED_WEAK_NAME(rings_own_part)(const RingsPartCfg *args)
{
    (void)args;
    return EMBED_NULL;
}

EMBED_WEAK_DEFAULT(rings_own_bytes)
EMBED_WEAK unsigned long long EMBED_WEAK_NAME(rings_own_bytes)(const RingsPartCfg *args)
{
    (void)args;
    return 0ULL;
}

EMBED_WEAK_DEFAULT(rings_own_positioned)
EMBED_WEAK void EMBED_WEAK_NAME(rings_own_positioned)(void)
{
    // a program with no rings of its own has no place to set
}
