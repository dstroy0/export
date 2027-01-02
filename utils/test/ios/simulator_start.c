// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// simulator_start.c: a program of the simulator of iOS. It goes to the folder of its first word, and then it becomes the
// program of its second word, with the words after it. The simulator starts each program at the root of the disk, and a
// suite reads and writes beside itself. The simulator lets a program do this, and a device lets none
extern int chdir(const char *path);
extern int execv(const char *path, char *const words[]);

int main(int count, char **words)
{
    if ((count < 3) || (chdir(words[1]) != 0))
    {
        return 126;
    }
    (void)execv(words[2], words + 2);
    return 127;
}
