// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// program_names.h: the names that a program goes by. A program gives its own in program/program_names_own.h on its
// include path. A build of base alone has no such file, and takes the names of base.
//
//   PROGRAM_NAME             The front of the names that the program gives the system: its pipes, its temporary files
//                            and its secrets. It is also the front of the folder of its settings in a tree.
//   PROGRAM_HOME_NAME        The folder of the program in the system's folder for settings. It is PROGRAM_NAME where
//                            the program gives none.
//   PROGRAM_SETTING          The front of its settings in the environment, as in <PROGRAM_SETTING>_HOME.
//
//   PROGRAM_NAME_ALSO        A second name, which a program can leave out. The program reads a secret under it, and the
//                            settings of a tree, where PROGRAM_NAME has none. It stores nothing new under it. The
//                            call home_also gives the folder of the program under it.
//   PROGRAM_SETTING_ALSO     A second front of its settings in the environment, which a program can leave out. The
//                            program reads it where PROGRAM_SETTING has no value.
//
//   PROGRAM_REPOSITORY       The repository on GitHub that its reports go to.
//   PROGRAM_VERSION          The version that the program and its reports give. A program without its own has that of
//                            base.
//
//   PROGRAM_SHARED_NAME      The folder that holds the files of its open windows. Programs that find the windows
//                            of each other give the same name here.
//   PROGRAM_SHARED_SETTING   The front of the settings that such programs give each other, as in
//                            <PROGRAM_SHARED_SETTING>_ROOT.
//
//   PROGRAM_TREE_MARKER      The file at the top of a tree that the program works on. The program walks up from its
//                            folder to that file, where the caller names no tree.
#ifndef PROGRAM_NAMES_H
#define PROGRAM_NAMES_H

#if defined(__has_include)
#if __has_include("program/program_names_own.h")
#include "program/program_names_own.h"
#endif
#endif

#ifndef PROGRAM_NAME
#define PROGRAM_NAME "base"
#define PROGRAM_SETTING "BASE"
#define PROGRAM_REPOSITORY "dstroy0/base"
#endif

#ifndef PROGRAM_VERSION
#define PROGRAM_VERSION "1.10.0"
#endif

#ifndef PROGRAM_HOME_NAME
#define PROGRAM_HOME_NAME PROGRAM_NAME
#endif

#ifndef PROGRAM_SHARED_NAME
#define PROGRAM_SHARED_NAME PROGRAM_NAME
#define PROGRAM_SHARED_SETTING PROGRAM_SETTING
#endif

#ifndef PROGRAM_TREE_MARKER
#define PROGRAM_TREE_MARKER "repotools.toml"
#endif

#endif
