// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_loader_driver.c: a shared library in the place of a driver (linux_loader.sh). It needs no other library

// a word of the library, which its two calls share
static int s_given;

__attribute__((visibility("default"))) int driver_given(int value)
{
    s_given = value;
    return 0;
}

__attribute__((visibility("default"))) int driver_answer(void)
{
    return s_given + 1;
}
