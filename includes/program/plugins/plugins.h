// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins.h: the records of the plugins, what the window takes in from outside its own code, and their bounds. The
// calls that read and write the plugins take these records. The calls and their tables are tabvla's
#ifndef PLUGINS_H
#define PLUGINS_H
#include "../../base/pool/pool.h"
#include "../../graphics/font/font_line.h"
#include "../../graphics/font/font_program.h"
#include "../../text/json_tree/json_tree.h"
#include "embed_dispatch_layout.h"

typedef struct PluginsIdCfg PluginsIdCfg;
typedef struct PluginsErrMsgCfg PluginsErrMsgCfg;
typedef struct PluginsErrMsgJsonCfg PluginsErrMsgJsonCfg;
typedef struct PluginsErrMsgJsonSpecCfg PluginsErrMsgJsonSpecCfg;
typedef struct PluginsJsonCfg PluginsJsonCfg;
typedef struct PluginsErrMsgJsonSpecTypeCfg PluginsErrMsgJsonSpecTypeCfg;
typedef struct PluginsIdKeyCfg PluginsIdKeyCfg;
typedef struct PluginsLanguagesPathCfg PluginsLanguagesPathCfg;
typedef struct PluginsGrammarOfCfg PluginsGrammarOfCfg;
typedef struct PluginsJsonOutCfg PluginsJsonOutCfg;
typedef struct PluginsJsonWriteCfg PluginsJsonWriteCfg;
typedef struct PluginsEachCfg PluginsEachCfg;
typedef struct PluginsIdEachCfg PluginsIdEachCfg;
typedef struct PluginColorCfg PluginColorCfg;
typedef struct PluginsEachIdCfg PluginsEachIdCfg;
typedef struct PluginIdCfg PluginIdCfg;
typedef struct PluginsIdNameValueCfg PluginsIdNameValueCfg;
typedef struct PluginsIdNameCfg PluginsIdNameCfg;
typedef struct PluginsRootCfg PluginsRootCfg;
typedef struct PluginsTreeCfg PluginsTreeCfg;
typedef struct PluginsSettingsOfCfg PluginsSettingsOfCfg;
typedef struct PluginsSettingCfg PluginsSettingCfg;
typedef struct PluginsSettingSetCfg PluginsSettingSetCfg;

// the max keys of extensions, names and paths the languages contain, and the max plugins the reader installs
#define LANGUAGE_PAIRS 4096u
#define USER_PLUGINS 1024u
// the max languages with a grammar, and the max bytes of a directive's mark
#define LANGUAGE_GRAMMARS 1024u
#define LANGUAGE_MARK_MAX 16u

// The grammar of one language as the caller reads it. The record holds the language's id, and the key of the grammar
// in the colorer. It also holds whether the tokens name a declaration. The last two members are the marks at the start
// of a directive's line and of its next line, empty for none
typedef struct
{
    char id[NAME_MAX_LEN];
    char key[NAME_MAX_LEN];
    int declares;
    char directive_mark[LANGUAGE_MARK_MAX];
    char directive_continued[LANGUAGE_MARK_MAX];
} LanguageGrammar;

// the bytes for a plugin's text and for its sample, as the generator writes a plugin
#define PLUGIN_TEXT_CAPACITY (1ULL << 20u)

// A plugin that comes with the program: its id, and the text of its plugin.json, `size` bytes. The record also holds
// the code of a script plugin, `code_size` bytes, EMBED_NULL for a plugin with no code
typedef struct
{
    const char *id;
    const unsigned char *text;
    unsigned long long size;
    const unsigned char *code;
    unsigned long long code_size;
} Bundled;


// A plugin as found: its id, and where it came from, "bundled" or "user". The record holds the folder of a reader's
// own, EMBED_NULL for one that comes with the program, and the text of its plugin.json. `json` is the tree of its
// settings and `root` its root, as the plugins module keeps them in memory. `json` is EMBED_NULL where the text is no
// JSON. A reader reads the tree and does not read the text again (plugins_settings.c)
typedef struct
{
    const char *id;
    const char *source;
    const char *folder;
    const char *text;
    unsigned long long size;
    const Json *json;
    unsigned int root;
} Plugin;

typedef struct
{
    void *context;
    const Plugin *plugin;
} EachPluginCfg;

// One color of a language plugin's palette: the name of the token that it colors, as the grammar names tokens. The
// value is as the plugin writes it, `#rrggbbaa`. The alpha is the token's luminosity over the editor's ground
struct PluginColorCfg
{
    void *context;
    const char *name;
    const char *value;
};
typedef void (*PluginColorEach)(const PluginColorCfg *args);

struct PluginIdCfg
{
    void *context;
    const char *id;
};
typedef void (*PluginIdEach)(const PluginIdCfg *args);


// The max font plugins that load. Then the max bytes of a font's sheet at FONT_PROGRAM_PIXELS_MAX, its largest height
#define PLUGINS_FONTS 8u
#define PLUGINS_FONT_SHEET_BYTES (1ULL << 24u)

typedef struct PluginsFontCfg PluginsFontCfg;

struct PluginsFontCfg
{
    const char *id;
    const char *text;
    unsigned long long size;
    unsigned int declared;
    FontProgram *program_out;
    VerbaLinea *err_msg;
    const FontProgram **programs_out;
    unsigned int *count_out;
    unsigned int code;
    const char *name;
    char *name_out;
    unsigned int kind;
    char byte;
};

struct PluginsIdCfg
{
    const char *id;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    const char *folder_read;
    const char *text;
    unsigned long long size;
    unsigned long long *bytes_out;
};

struct PluginsErrMsgCfg
{
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int spec;
    const char *dir;
    int replace;
    char *folder;
};

struct PluginsErrMsgJsonCfg
{
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int grammar;
    const char *tree;
    const char *name;
    VerbaLinea *out;
};

struct PluginsErrMsgJsonSpecCfg
{
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int spec;
    Json *draft;
};

struct PluginsJsonCfg
{
    const Json *json;
    const char *tree;
    const char *name;
    unsigned int each_u32;
};

struct PluginsErrMsgJsonSpecTypeCfg
{
    VerbaLinea *err_msg;
    Json *json_out;
    unsigned int spec;
};

struct PluginsIdKeyCfg
{
    const char *id;
    char *key;
    VerbaLinea *err_msg;
};

struct PluginsGrammarOfCfg
{
    const char *path;
    const char *id;
    int store;
    LanguageGrammar *grammar_out;
};

struct PluginsLanguagesPathCfg
{
    const char *path;
    char *id_out;
};

struct PluginsJsonOutCfg
{
    const Json *json;
    VerbaLinea *out;
    unsigned int plugin;
};

struct PluginsJsonWriteCfg
{
    const Json *json;
    unsigned int plugin;
    const char *dir;
    int replace;
    char *folder;
    VerbaLinea *err_msg;
};

struct PluginsEachCfg
{
    void (*each)(const EachPluginCfg *args);
    void *context;
};

struct PluginsIdEachCfg
{
    const char *id;
    PluginColorEach each;
    void *context;
};

struct PluginsEachIdCfg
{
    PluginIdEach each;
    void *context;
};

struct PluginsIdNameValueCfg
{
    const char *id;
    const char *name;
    const char *value;
};


struct PluginsIdNameCfg
{
    char *id_out;
    const char *name;
};

struct PluginsRootCfg
{
    const char *root;
};

struct PluginsTreeCfg
{
    char *tree_out;
};


struct PluginsSettingsOfCfg
{
    const char *id;
    void (*each)(const EachPluginCfg *args);
    void *context;
};

struct PluginsSettingCfg
{
    const Json *json;
    unsigned int node;
    const char *key;
};

struct PluginsSettingSetCfg
{
    const char *id;
    const char *object;
    const char *name;
    const char *value;
};


#endif
