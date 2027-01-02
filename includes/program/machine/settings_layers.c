// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_layers.c: the settings in force from the reader's chain and the tree's. Each part of a file goes over the
// parts before it, and the call reads each `${name}`. It reports every problem once
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../text/messages/messages.h"
#include "settings_internal.h"
#include "state.h"

// A setting as every part sets it, the last located: its key, and the chain and the node of its value
typedef struct
{
    const char *key;
    const MachineChain *chain;
    unsigned int value;
} LayerRaw;

// What a `${name}` reads: the settings in force by key, in the read's cell with the max records that it holds. Also the
// tree's folder, the reader's home folder and the system, and the names that nothing gives. Then the count of the
// settings that the names went through. Last, the texts that the call reads a value into, one, and one for each depth
// where a name reads another. Each is a scratch of the call on the temporary tier, which grows to the value
typedef struct
{
    LayerRaw *raw;
    unsigned int raws;
    unsigned int raw_capacity;
    const char *root;
    char home[PATH_MAX_LEN];
    const char *system;
    unsigned int depth;
    char missing[SETTINGS_PROBLEMS][NAME_MAX_LEN];
    unsigned int missings;
    unsigned int reads;
    PlatformText value_text;
    PlatformText depth_text[SETTINGS_NAMES_DEEP + 1u];
    int refused;
} Names;

// The lists one read fills, in its cell: the parts, their values and the types' settings. Also the key of each value
// that the layers have so far, each in the tree of its file, and their count
typedef struct
{
    Part *parts;
    PartValue *values;
    TypeSet *types;
    const char **set;
    unsigned int sets;
} LayerLists;

unsigned int settings_text_store(const SettingsTextLengthCtx *args)
{
    const char *text = args->text;
    // the texts grow for the whole read, and thus they are on the movable tier until the read ends
    if (args->layers->capacity == 0ULL)
    {
        platform_text_begun(&args->layers->grown, SETTINGS_TEXT, platform_place_g_settings_owner,
                            PLATFORM_TIER_MOVABLE);
        args->layers->capacity = SETTINGS_TEXT;
    }
    // a place is below SETTINGS_TEXT, which an unsigned int stores
    const unsigned int at = (unsigned int)args->layers->used;
    mmgr_line_put_n(&args->layers->grown.line, text, args->length);
    mmgr_line_ch(&args->layers->grown.line, '\0');
    if (!mmgr_line_ok(&args->layers->grown.line))
    {
        // the texts before this one stay, and a shorter text after it can still have room
        platform_text_cut(&args->layers->grown, args->layers->used);
        args->layers->refused = 1;
        return 0u;
    }
    args->layers->used += args->length + 1ULL;
    return at;
}

// whether the layers' text at `place` is the `length` bytes of `text`. The read compares it a piece at a time, as the
// texts are in a movable cell
EMBED_INLINE int layers_text_is(const Layers *layers, unsigned int place, const char *text, unsigned long long length)
{
    int same = 1;
    for (unsigned long long at = 0ULL; same && (at < length); at += NAME_MAX_LEN)
    {
        char piece[NAME_MAX_LEN];
        const unsigned long long count = ((length - at) < NAME_MAX_LEN) ? (length - at) : NAME_MAX_LEN;
        same = platform_text_read(&layers->grown, place + at, piece, count) &&
               (memor.cmp(&(MemoriaCfg){.src = piece, .other = text + at, .bytes = count}) == 0);
    }
    char end = '\0';
    return same && platform_text_read(&layers->grown, place + length, &end, 1ULL) && (end == '\0');
}

// The layers' texts moved from the movable tier into one persistent cell at their count, as they grow no more and
// outlast the call. 1, or 0 where the pool refused the cell, and the texts are then as they were
EMBED_INLINE int layers_text_kept(Layers *layers)
{
    char *const cell =
        (char *)platform_cell_taken(layers->used, platform_place_g_settings_owner, PLATFORM_TIER_PERSISTENT);
    if ((cell == EMBED_NULL) || !platform_text_read(&layers->grown, 0ULL, cell, layers->used))
    {
        platform_cell_released(cell, platform_place_g_settings_owner);
        return 0;
    }
    platform_text_ended(&layers->grown);
    layers->grown.tier = PLATFORM_TIER_PERSISTENT;
    layers->grown.cell = cell;
    layers->grown.capacity = layers->used;
    layers->grown.max = layers->used;
    layers->grown.line = mmgr_line_over(cell, (embed_word)layers->used);
    layers->grown.line.at = (embed_word)(layers->used - 1ULL);
    layers->capacity = layers->used;
    layers->text = cell;
    return 1;
}

// the problem of a read of `file` with no memory, into `problem` of PATH_MAX_LEN * 2 bytes
EMBED_INLINE void refusal_written(const char *file, char *problem)
{
    VerbaLinea line = {problem, PATH_MAX_LEN * 2u, 0ULL};
    command_line_message_put(&(MessageCfg){.id = "settings.chain-no-memory",
                                           .out = &line,
                                           .names = (const char *const[]){"file"},
                                           .values = (const char *const[]){file},
                                           .count = 1u});
    mmgr_line_finish(&line);
}

// a refusal of the pool since the last report, reported as a problem of `file`
EMBED_INLINE void refusal_report(Layers *layers, const char *file)
{
    if (layers->refused)
    {
        char problem[PATH_MAX_LEN * 2u];
        refusal_written(file, problem);
        EMBED_CALL(settings_layers_problem_internal.problem, SettingsLayersProblemCtx, .layers = layers,
                   .problem = problem);
        layers->refused = 0;
    }
}

void settings_problem(const SettingsLayersProblemCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->problem, .cap = POOL_BYTES});
    for (unsigned int at = 0u; at < args->layers->problems; at += 1u)
    {
        if (layers_text_is(args->layers, args->layers->problem[at], args->problem, length))
        {
            return;
        }
    }
    if (args->layers->problems < (SETTINGS_PROBLEMS * 2u))
    {
        const unsigned int place = EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx,
                                              .layers = args->layers, .text = args->problem, .length = length);
        // a problem with no room reads as the one that says so
        args->layers->problem[args->layers->problems] = (place != 0u) ? place : args->layers->untold;
        args->layers->problems += 1u;
    }
}

typedef struct
{
    const MachineChain *chain;
    unsigned int value;
    VerbaLinea *out;
    Layers *layers;
    const char *file;
    const char *key;
    LayerText *texts;
    unsigned int *count;
    unsigned int text;
    const char *part;
    const MachineChain *reader;
    const MachineChain *tree;
    unsigned int parts;
    const Part *part_at;
    const TypeSet *set;
    const char *type;
    unsigned long long type_length;
    Names *names;
    LayerLists *lists;
} SettingsLayersCtx;
EMBED_INLINE void value_write(const SettingsLayersCtx *args);

// what `${name}` reads into `out`. 1, or 0 where nothing gives it, with the name recorded among the absent ones
static int layers_look(const EachNameLengthOutCfg *args)
{
    const char *name = args->name;
    VerbaLinea *out = args->out;
    Names *const names = (Names *)args->context;
    int found = 0;
    char variable[NAME_MAX_LEN];
    if ((args->length == 4ULL) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "home", .bytes = 4u}) == 0))
    {
        mmgr_line_put(out, names->home);
        found = names->home[0] != '\0';
    }
    else if ((args->length == 4ULL) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "tree", .bytes = 4u}) == 0))
    {
        mmgr_line_put(out, names->root);
        found = names->root[0] != '\0';
    }
    else if ((args->length == 6ULL) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "system", .bytes = 6u}) == 0))
    {
        mmgr_line_put(out, names->system);
        found = 1;
    }
    else if ((args->length > 4ULL) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "env:", .bytes = 4u}) == 0))
    {
        VerbaLinea line = {variable, EMBED_SIZEOF(variable), 0ULL};
        mmgr_line_put_n(&line, name + 4, args->length - 4ULL);
        mmgr_line_finish(&line);
        found = EMBED_CALL(query_name_out_internal.environment_write, QueryNameOutCtx, .name = variable, .out = out);
    }
    else if ((args->length > 8ULL) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "setting:", .bytes = 8u}) == 0) &&
             (names->depth < SETTINGS_NAMES_DEEP) && (names->reads < SETTINGS_READS))
    {
        names->reads += 1u;
        unsigned int at = names->raws;
        while (!found && (at > 0u))
        {
            const LayerRaw *const raw = &names->raw[at - 1u];
            if ((cellul.len(&(CatenaFinitaCfg){.src = raw->key, .cap = POOL_BYTES}) == (args->length - 8ULL)) &&
                (memor.cmp(&(MemoriaCfg){.src = raw->key, .other = name + 8, .bytes = args->length - 8ULL}) == 0))
            {
                names->depth += 1u;
                // the value read goes on with the same names, which its own `${name}` reads
                EMBED_CALL(value_write, SettingsLayersCtx, .names = names, .chain = raw->chain, .value = raw->value,
                           .out = out);
                names->depth -= 1u;
                found = 1;
            }
            at -= 1u;
        }
    }
    if (!found && (names->missings < SETTINGS_PROBLEMS))
    {
        VerbaLinea line = {names->missing[names->missings], NAME_MAX_LEN, 0ULL};
        mmgr_line_put_n(&line, name, args->length);
        mmgr_line_finish(&line);
        names->missings += 1u;
    }
    return found;
}

// a value with each `${name}` in its texts read, as the page reads it back: a string's text, else compact JSON
static void json_expand(const SettingsLayersCtx *args);

EMBED_INLINE void value_write(const SettingsLayersCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->chain->json,
                   .node = args->value, .length_pointer = &length);
    if (text != EMBED_NULL)
    {
        EMBED_CALL(settings_text_internal.expand, SettingsTextCtx, .text = text, .length = length, .look = layers_look,
                   .context = args->names, .out_verba_linea_pointer = args->out);
        return;
    }
    json_expand(args);
}

static void json_expand(const SettingsLayersCtx *args)
{
    VerbaLinea *out = args->out;
    const JsonTreeJsonNode *const node = &args->chain->json.node[args->value];
    if (node->type == CFG_JSON_STRING)
    {
        // the text of this depth, begun anew in the cell that it has
        PlatformText *const depth = &args->names->depth_text[args->names->depth];
        platform_text_reset(depth);
        unsigned long long length = 0ULL;
        const char *const text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->chain->json,
                       .node = args->value, .length_pointer = &length);
        EMBED_CALL(settings_text_internal.expand, SettingsTextCtx, .text = text, .length = length, .look = layers_look,
                   .context = args->names, .out_verba_linea_pointer = &depth->line);
        args->names->refused |= mmgr_line_ok(&depth->line) ? 0 : 1;
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out,
                   .text = platform_text_bytes(depth), .length = platform_text_size(depth));
        return;
    }
    if ((node->type != CFG_JSON_ARRAY) && (node->type != CFG_JSON_OBJECT))
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &args->chain->json,
                   .node = args->value, .out = out, .indent = 0u, .sorted = 0);
        return;
    }
    const int object = node->type == CFG_JSON_OBJECT;
    mmgr_line_ch(out, object ? '{' : '[');
    for (unsigned int child = node->first; child != JSON_NONE; child = args->chain->json.node[child].next)
    {
        mmgr_line_put(out, (child != node->first) ? "," : "");
        if (object)
        {
            const char *const key = args->chain->json.text + args->chain->json.node[child].key;
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = key,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}));
            mmgr_line_ch(out, ':');
        }
        EMBED_CALL(json_expand, SettingsLayersCtx, .names = args->names, .lists = args->lists, .chain = args->chain,
                   .value = child, .out = out);
    }
    mmgr_line_ch(out, object ? '}' : ']');
}

// each name `missing` that the setting `key` of `file` names and nothing gives, reported as a problem
EMBED_INLINE void missing_report(const SettingsLayersCtx *args)
{
    Layers *layers = args->layers;
    for (unsigned int at = 0u; at < args->names->missings; at += 1u)
    {
        char problem[PATH_MAX_LEN * 2u];
        VerbaLinea line = {problem, EMBED_SIZEOF(problem), 0ULL};
        command_line_message_put(
            &(MessageCfg){.id = "settings-layers.variable-undefined",
                          .out = &line,
                          .names = (const char *const[]){"file", "key", "variable"},
                          .values = (const char *const[]){args->file, args->key, args->names->missing[at]},
                          .count = 3u});
        mmgr_line_finish(&line);
        EMBED_CALL(settings_layers_problem_internal.problem, SettingsLayersProblemCtx, .layers = layers,
                   .problem = problem);
    }
    args->names->missings = 0u;
}

// a text put among the layers' over or under. The call reads the parts from the one in force first, and set_before
// lets the first value of each key here alone. A key past the room of the list is a refusal, which the read reports
EMBED_INLINE void layer_text_set(const SettingsLayersCtx *args)
{
    unsigned int *count = args->count;
    if (*count == LAYERS_KEYS)
    {
        args->layers->refused = 1;
    }
    else
    {
        args->texts[*count] =
            (LayerText){EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx,
                                   .layers = args->layers, .text = args->key,
                                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES})),
                        args->text};
        *count += 1u;
    }
}

// whether a part read before this one sets `key`
EMBED_INLINE int set_before(const SettingsLayersCtx *args)
{
    for (unsigned int at = 0u; at < args->lists->sets; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->lists->set[at], .other = args->key, .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// a part that sets `key` put after `from`. A part past the room of the list is a refusal, which the read reports
EMBED_INLINE void source_append(const SettingsLayersCtx *args)
{
    Layers *layers = args->layers;
    unsigned int text = args->text;
    if (layers->froms == LAYERS_SOURCES)
    {
        layers->refused = 1;
    }
    else
    {
        layers->from[layers->froms] = (LayerSource){
            EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = layers,
                       .text = args->key,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES})),
            EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = layers,
                       .text = args->file,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES})),
            (args->part != EMBED_NULL)
                ? EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = layers,
                             .text = args->part,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = args->part, .cap = POOL_BYTES}))
                : 0u,
            args->part != EMBED_NULL, text};
        layers->froms += 1u;
    }
}

// a value read with each `${name}` in it read, stored in the layers' texts. The call reports each name that nothing
// gives as a problem of the file and the key. Its place, or 0 where the pool refused its room, which the call reports
// as a problem of the file
EMBED_INLINE unsigned int layer_read_store(const SettingsLayersCtx *args)
{
    Layers *layers = args->layers;
    PlatformText *const read = &args->names->value_text;
    platform_text_reset(read);
    args->names->depth = 0u;
    args->names->refused = 0;
    EMBED_CALL(value_write, SettingsLayersCtx, .names = args->names, .lists = args->lists, .chain = args->chain,
               .value = args->value, .out = &read->line);
    if (args->names->refused || !mmgr_line_ok(&read->line))
    {
        args->names->missings = 0u;
        layers->refused = 1;
        refusal_report(layers, args->file);
        return 0u;
    }
    EMBED_CALL(missing_report, SettingsLayersCtx, .names = args->names, .lists = args->lists, .layers = layers,
               .file = args->file, .key = args->key);
    const unsigned int place =
        EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = layers,
                   .text = platform_text_bytes(read), .length = platform_text_size(read));
    refusal_report(layers, args->file);
    return place;
}

// The problem of a read with no memory written into the record, and stored before each other text. It names the file of
// the user, or the first file of the tree. Where no file read, it is the first problem of the chains. A read of no file
// and no problem has none
EMBED_INLINE void untold_stored(Layers *layers, const MachineChain *reader, const MachineChain *tree)
{
    char *const told = layers->refusal + 1;
    if ((reader->files != 0u) || (tree->files != 0u))
    {
        refusal_written((reader->files != 0u) ? layers->own_file : tree->file[0], told);
    }
    else if ((reader->problems != 0u) || (tree->problems != 0u))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = told,
                                             .src = (reader->problems != 0u) ? reader->problem[0] : tree->problem[0],
                                             .cap = PATH_MAX_LEN * 2u});
    }
    if (told[0] != '\0')
    {
        layers->untold =
            EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = layers, .text = told,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = told, .cap = PATH_MAX_LEN * 2u}));
    }
}

// the layers begun: every count and every key's place 0, and the texts begun anew with the empty text at their first
// place. Also the system named, the last file of the `reader` its own, and the problems that the `reader` and the
// `tree` found
EMBED_INLINE void layers_begun(const SettingsLayersCtx *args)
{
    Layers *const layers = args->layers;
    memor.set(&(MemoriaCfg){.dst = layers, .val = 0, .bytes = EMBED_SIZEOF(*layers)});
    (void)EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = layers, .text = "",
                     .length = 0ULL);
    layers->system = settings_system();
    if (args->reader->files != 0u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = layers->own_file, .bytes = PATH_MAX_LEN, .src = args->reader->file[args->reader->files - 1u]});
        layers->has_own_file = 1;
    }
    untold_stored(layers, args->reader, args->tree);
    for (unsigned int at = 0u; at < args->reader->problems; at += 1u)
    {
        EMBED_CALL(settings_layers_problem_internal.problem, SettingsLayersProblemCtx, .layers = layers,
                   .problem = args->reader->problem[at]);
    }
    for (unsigned int at = 0u; at < args->tree->problems; at += 1u)
    {
        EMBED_CALL(settings_layers_problem_internal.problem, SettingsLayersProblemCtx, .layers = layers,
                   .problem = args->tree->problem[at]);
    }
}

// every setting the first `parts` of the parts set, each as its part sets it, the last located, for
// `${setting:name}`
EMBED_INLINE void raws_put(const SettingsLayersCtx *args)
{
    for (unsigned int at = 0u; at < args->parts; at += 1u)
    {
        const Part *const part = &args->lists->parts[at];
        for (unsigned int each = 0u; (each < part->count) && (args->names->raws < args->names->raw_capacity);
             each += 1u)
        {
            const PartValue *const value = &args->lists->values[part->first + each];
            args->names->raw[args->names->raws] = (LayerRaw){value->key, part->chain, value->value};
            args->names->raws += 1u;
        }
    }
}

// the value `value` of `part_at`, which sets `key` to the stored text `text`, put among the layers' over or under by
// the part's rank. It goes over where it ranks over, or where it is the reader's own and names another value. Then the
// key is the reader's own. It goes under where it ranks under
EMBED_INLINE void value_ranked(const SettingsLayersCtx *args)
{
    Layers *const layers = args->layers;
    const Part *const part = args->part_at;
    // a value of the reader's own that names another is over the files it takes
    PlatformText *const back = &args->names->value_text;
    platform_text_reset(back);
    EMBED_CALL(state_json.read_back, StateJsonCfg, .json = &part->chain->json, .value = args->value,
               .out = &back->line);
    layers->refused |= mmgr_line_ok(&back->line) ? 0 : 1;
    const int named =
        cellul.find(&(CatenaFinitaCfg){
            .src = platform_text_bytes(back), .cap = POOL_BYTES, .other = "${", .other_cap = POOL_BYTES}) != EMBED_NULL;
    if ((part->rank == RANK_OVER) || ((part->rank == RANK_OWN) && named))
    {
        EMBED_CALL(layer_text_set, SettingsLayersCtx, .names = args->names, .lists = args->lists, .layers = layers,
                   .texts = layers->over, .count = &layers->overs, .key = args->key, .text = args->text);
    }
    // the keys of the reader's own with a name are among those over the files, whose list says where it is full
    if ((part->rank == RANK_OWN) && named && (layers->owner < LAYERS_KEYS))
    {
        layers->own[layers->owner] = EMBED_CALL(
            settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = layers, .text = args->key,
            .length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES}));
        layers->owner += 1u;
    }
    if (part->rank == RANK_UNDER)
    {
        EMBED_CALL(layer_text_set, SettingsLayersCtx, .names = args->names, .lists = args->lists, .layers = layers,
                   .texts = layers->under, .count = &layers->unders, .key = args->key, .text = args->text);
    }
}

// each value `part_at` sets read and stored, ranked where no part read before it sets its key, and its source put
// after the layers' sources
EMBED_INLINE void layer_part_read(const SettingsLayersCtx *args)
{
    const Part *const part = args->part_at;
    const char *const file = part->chain->file[part->file];
    for (unsigned int each = 0u; each < part->count; each += 1u)
    {
        const PartValue *const value = &args->lists->values[part->first + each];
        const unsigned int text = EMBED_CALL(layer_read_store, SettingsLayersCtx, .names = args->names,
                                             .lists = args->lists, .layers = args->layers, .chain = part->chain,
                                             .value = value->value, .file = file, .key = value->key);
        // a value that has no room sets nothing
        if (text == 0u)
        {
            continue;
        }
        if (!EMBED_CALL(set_before, SettingsLayersCtx, .names = args->names, .lists = args->lists, .key = value->key))
        {
            EMBED_CALL(value_ranked, SettingsLayersCtx, .names = args->names, .lists = args->lists,
                       .layers = args->layers, .part_at = part, .value = value->value, .key = value->key, .text = text);
        }
        // the lists have room for each value of the parts
        args->lists->set[args->lists->sets] = value->key;
        args->lists->sets += 1u;
        EMBED_CALL(source_append, SettingsLayersCtx, .names = args->names, .lists = args->lists, .layers = args->layers,
                   .key = value->key, .file = file, .part = part->part, .text = text);
        refusal_report(args->layers, file);
    }
}

// the member `value` of the settings object that a type of file's key sets in `set`, of the type `type`, read. That is
// a problem where it is not theme.dark or theme.light. Else the call stores it, among the layers' types where the type
// and the key are not there yet. It puts its source, the set's key and its own, after the layers' sources
EMBED_INLINE void type_member_read(const SettingsLayersCtx *args)
{
    Layers *const layers = args->layers;
    const TypeSet *const set = args->set;
    const Json *const json = &set->chain->json;
    const char *const file = set->chain->file[set->file];
    const char *const key = json->text + json->node[args->value].key;
    if ((!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "theme.dark", .cap = POOL_BYTES})) &&
        (!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "theme.light", .cap = POOL_BYTES})))
    {
        char problem[PATH_MAX_LEN * 2u];
        VerbaLinea line = {problem, EMBED_SIZEOF(problem), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "settings-layers.theme-per-language",
                                               .out = &line,
                                               .names = (const char *const[]){"file", "part", "key"},
                                               .values = (const char *const[]){file, set->key, key},
                                               .count = 3u});
        mmgr_line_finish(&line);
        EMBED_CALL(settings_layers_problem_internal.problem, SettingsLayersProblemCtx, .layers = layers,
                   .problem = problem);
        return;
    }
    const unsigned int text =
        EMBED_CALL(layer_read_store, SettingsLayersCtx, .names = args->names, .lists = args->lists, .layers = layers,
                   .chain = set->chain, .value = args->value, .file = file, .key = key);
    if (text == 0u)
    {
        return;
    }
    const unsigned long long key_length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES});
    const unsigned int type_text = EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx,
                                              .layers = layers, .text = args->type, .length = args->type_length);
    int known = 0;
    for (unsigned int each = 0u; !known && (each < layers->types); each += 1u)
    {
        known = layers_text_is(layers, layers->type[each].type, args->type, args->type_length) &&
                layers_text_is(layers, layers->type[each].key, key, key_length);
    }
    if (!known && (layers->types == LAYERS_KEYS))
    {
        layers->refused = 1;
    }
    else if (!known)
    {
        layers->type[layers->types] =
            (TypeText){type_text,
                       EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = layers,
                                  .text = key, .length = key_length),
                       text};
        layers->types += 1u;
    }
    char from[NAME_MAX_LEN * 2u];
    VerbaLinea named = {from, EMBED_SIZEOF(from), 0ULL};
    mmgr_line_put(&named, set->key);
    mmgr_line_ch(&named, ' ');
    mmgr_line_put(&named, key);
    mmgr_line_finish(&named);
    EMBED_CALL(source_append, SettingsLayersCtx, .names = args->names, .lists = args->lists, .layers = layers,
               .key = from, .file = file, .part = EMBED_NULL, .text = text);
    refusal_report(layers, file);
}

// each member of the settings object a type of file's key sets in `set` read
EMBED_INLINE void type_set_read(const SettingsLayersCtx *args)
{
    const TypeSet *const set = args->set;
    const Json *const json = &set->chain->json;
    const char *type = EMBED_NULL;
    unsigned long long type_length = 0ULL;
    EMBED_CALL(settings_key_internal.type_get, SettingsKeyCtx, .key = set->key, .type = &type,
               .length_pointer = &type_length);
    for (unsigned int member = json->node[set->object].first; member != JSON_NONE; member = json->node[member].next)
    {
        EMBED_CALL(type_member_read, SettingsLayersCtx, .names = args->names, .lists = args->lists,
                   .layers = args->layers, .set = set, .value = member, .type = type, .type_length = type_length);
    }
}

// The texts of the layers at their end. Where the pool refuses their persistent cell, the layers are empty. Their one
// problem is then that of a read with no memory, which the record itself holds. The same goes for layers with a
// problem that has no text
EMBED_INLINE void layers_ended(Layers *layers, const char *file)
{
    refusal_report(layers, file);
    if (((layers->untold != 0u) || (layers->problems == 0u)) && layers_text_kept(layers))
    {
        return;
    }
    layers->overs = 0u;
    layers->unders = 0u;
    layers->owner = 0u;
    layers->froms = 0u;
    layers->types = 0u;
    layers->files = 0u;
    layers->refused = 0;
    platform_text_ended(&layers->grown);
    layers->text = layers->refusal;
    // layers with no file and no problem have nothing to tell
    layers->problem[0] = 1u;
    layers->problems = (layers->refusal[1] != '\0') ? 1u : 0u;
}

void settings_layers(const SettingsRootCfg *args)
{
    const char *root = args->root;
    // the names that the read expands and its lists, records of this call
    Names names_read;
    LayerLists lists_read;
    memor.set(&(MemoriaCfg){.dst = &names_read, .val = 0, .bytes = EMBED_SIZEOF(names_read)});
    memor.set(&(MemoriaCfg){.dst = &lists_read, .val = 0, .bytes = EMBED_SIZEOF(lists_read)});
    Names *const names = &names_read;
    LayerLists *const lists = &lists_read;
    EMBED_CALL(layers_begun, SettingsLayersCtx, .names = names, .lists = lists, .layers = args->layers,
               .reader = args->reader, .tree = args->tree);
    // the files' members counted first: they bound the values and the types' settings; a file has three parts at most.
    // The lists and the settings in force are one cell of the read, given back as it ends
    const unsigned int files = args->reader->files + args->tree->files;
    unsigned int members = 0u;
    for (unsigned int at = 0u; at < files; at += 1u)
    {
        const int of_tree = at >= args->reader->files;
        members +=
            EMBED_CALL(settings_layers_internal.file_members, MachineSettingsLayersCtx, .layers = args->layers,
                       .chain = of_tree ? args->tree : args->reader, .file = of_tree ? (at - args->reader->files) : at);
    }
    const unsigned long long parts_bytes = (unsigned long long)files * LAYER_FILE_PARTS * EMBED_SIZEOF(Part);
    const unsigned long long values_bytes = (unsigned long long)members * EMBED_SIZEOF(PartValue);
    const unsigned long long types_bytes = (unsigned long long)members * EMBED_SIZEOF(TypeSet);
    const unsigned long long raws_bytes = (unsigned long long)members * EMBED_SIZEOF(LayerRaw);
    const char *const whole =
        args->layers->has_own_file ? args->layers->own_file : ((args->tree->files != 0u) ? args->tree->file[0] : "");
    const unsigned long long sets_bytes = (unsigned long long)members * EMBED_SIZEOF(const char *);
    const unsigned long long lists_bytes = parts_bytes + values_bytes + types_bytes + raws_bytes + sets_bytes;
    char *const cell = g_platform_guard->temporary_buf_alloc(lists_bytes, g_settings_owner);
    if (cell == EMBED_NULL)
    {
        args->layers->refused = lists_bytes != 0ULL;
        layers_ended(args->layers, whole);
        return;
    }
    // the scratch of the read's values, each text in its own cell
    platform_text_begun(&names->value_text, SETTINGS_TEXT, platform_place_g_settings_owner, PLATFORM_TIER_TEMPORARY);
    for (unsigned int at = 0u; at <= SETTINGS_NAMES_DEEP; at += 1u)
    {
        platform_text_begun(&names->depth_text[at], SETTINGS_TEXT, platform_place_g_settings_owner,
                            PLATFORM_TIER_TEMPORARY);
    }
    lists->parts = (Part *)(void *)cell;
    lists->values = (PartValue *)(void *)(cell + parts_bytes);
    lists->types = (TypeSet *)(void *)(cell + parts_bytes + values_bytes);
    names->raw = (LayerRaw *)(void *)(cell + parts_bytes + values_bytes + types_bytes);
    names->raw_capacity = members;
    lists->set = (const char **)(void *)(cell + parts_bytes + values_bytes + types_bytes + raws_bytes);
    const MachineSettingsPartsCtx filled = {lists->parts, lists->values, lists->types, files * LAYER_FILE_PARTS,
                                            members,      members};
    unsigned int parts = 0u;
    unsigned int values = 0u;
    unsigned int types = 0u;
    const unsigned int last = (args->reader->files != 0u) ? (args->reader->files - 1u) : 0u;
    for (unsigned int at = 0u; at < files; at += 1u)
    {
        const int of_tree = at >= args->reader->files;
        const MachineChain *const chain = of_tree ? args->tree : args->reader;
        const unsigned int file = of_tree ? (at - args->reader->files) : at;
        // each chain holds at max SETTINGS_DEEPEST files, and so the two chains' files always fit
        if (args->layers->files < (SETTINGS_DEEPEST * 2u)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            args->layers->file[args->layers->files] =
                EMBED_CALL(settings_text_length_internal.text_store, SettingsTextLengthCtx, .layers = args->layers,
                           .text = chain->file[file],
                           .length = cellul.len(&(CatenaFinitaCfg){.src = chain->file[file], .cap = POOL_BYTES}));
            args->layers->files += 1u;
        }
        parts = EMBED_CALL(settings_layers_internal.file_parts, MachineSettingsLayersCtx, .layers = args->layers,
                           .chain = chain, .file = file, .of_tree = of_tree, .own = !of_tree && (file == last),
                           .parts_u32 = parts, .values_u32s = &values, .types_u32s = &types, .lists = &filled);
    }
    // every setting as the parts set it, the last located, for `${setting:name}`
    names->raws = 0u;
    names->root = root;
    names->system = args->layers->system;
    names->missings = 0u;
    EMBED_CALL(settings_internal.home, MachineSettingsCtx, .out = names->home);
    EMBED_CALL(raws_put, SettingsLayersCtx, .names = names, .lists = lists, .parts = parts);
    for (unsigned int at = parts; at > 0u; at -= 1u)
    {
        EMBED_CALL(layer_part_read, SettingsLayersCtx, .names = names, .lists = lists, .layers = args->layers,
                   .part_at = &lists->parts[at - 1u]);
    }
    for (unsigned int at = types; at > 0u; at -= 1u)
    {
        EMBED_CALL(type_set_read, SettingsLayersCtx, .names = names, .lists = lists, .layers = args->layers,
                   .set = &lists->types[at - 1u]);
    }
    // the scratch goes back before the persistent cell of the texts comes
    for (unsigned int at = SETTINGS_NAMES_DEEP + 1u; at > 0u; at -= 1u)
    {
        platform_text_ended(&names->depth_text[at - 1u]);
    }
    platform_text_ended(&names->value_text);
    g_platform_guard->buf_release(cell, g_settings_owner);
    layers_ended(args->layers, whole);
}
