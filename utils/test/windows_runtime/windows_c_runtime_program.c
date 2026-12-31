// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_c_runtime_program.c: a program that keeps the C runtime of Windows and links the objects of MMgr
// (windows_runtime.sh). It calls two names of the runtime, which the string shim of MMgr could define a second time
#include "embed_types.h"

embed_address strnlen(const char *text, embed_address most);
embed_address wcsnlen(const embed_u16 *text, embed_address most);

int main(int count, char **words)
{
    // the count of the words is 1 at the fewest, and thus the compiler keeps both calls
    const embed_address one = strnlen(words[0], (embed_address)count);
    static const embed_u16 s_four[] = {102u, 111u, 117u, 114u, 0u};
    const embed_address other = wcsnlen(s_four, 3u + (embed_address)count);
    return ((one == 1u) && (other == 4u)) ? 0 : 1;
}
