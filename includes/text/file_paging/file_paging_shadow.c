// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_shadow.c: where the shadows of a program are (file_paging.h). They have a folder in the folder of the
// program, and the name of each starts with the number of its process. Thus a shadow that a stopped process left is
// one that the next start can tell from those in use. Also the shadow that the system removes, and the map of a shadow
#include "base/system_calls/command_line_base.h"
#include "base/system_calls/command_line_base_calls.h"
#include "base/system_calls/query_internal.h"
#include "base/system_calls/system_calls.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "file_paging.h"
#include "file_paging_internal.h"
#include "text/text.h"
#include "verba_scribo/verba_linea.h"

// the path of the folder `name` of the shadows into `folder`, PATH_MAX_LEN bytes. 1, or 0 where the system has none
static int shadow_folder(const char *name, char *folder)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(folder, PATH_MAX_LEN);
    mmgr_line_put(&line, home);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    return (mmgr_line_finish(&line) != 0ULL) && platform_folders_made(folder, 0700u);
}

int file_paging_shadow_named(const FilePagingNameCfg *args)
{
    char folder[PATH_MAX_LEN];
    if (!shadow_folder(args->name, folder))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(args->path, PATH_MAX_LEN);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_decimal(&line, platform_process_id(), 1u);
    mmgr_line_ch(&line, '-');
    mmgr_line_decimal(&line, args->number, 1u);
    return mmgr_line_finish(&line) != 0ULL;
}

// a file of the folder of the shadows at `context`, which goes where its process runs no more
static void shadow_left(void *context, const char *name, int is_folder)
{
    const char *const folder = (const char *)context;
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = NAME_MAX_LEN);
    const unsigned long long number = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = name, .size = length);
    // the number of a process fits an unsigned int on each system
    if (is_folder || EMBED_CALL(pid_internal.process_running, PidCtx, .pid = (unsigned int)number))
    {
        return;
    }
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    if (mmgr_line_finish(&line) != 0ULL)
    {
        (void)platform_file_removed(path);
    }
}

void file_paging_shadows_swept(const FilePagingNameCfg *args)
{
    char folder[PATH_MAX_LEN];
    if (shadow_folder(args->name, folder))
    {
        (void)platform_folder_listed(folder, shadow_left, folder);
    }
}

int file_paging_temporary_made(FilePaged *paged, const char *path)
{
    TemporaryFile file = {0ULL};
    const int made =
        command_line_temporary_file_init(&(FileTemporaryFileCtx){.file_temporary_file_pointer = &file, .path = path});
    paged->temporary = file.handle;
    return made;
}

int file_paging_temporary_put(const FilePagingShadowCfg *args)
{
    const TemporaryFile file = {args->paged->temporary};
    return command_line_temporary_file_write(&(BytesCtx){
        .bytes = args->text, .size = args->size, .file_temporary_file_pointer_other = &file, .at = args->at});
}

int file_paging_temporary_read(const FilePagingShadowCfg *args)
{
    const TemporaryFile file = {args->paged->temporary};
    return command_line_temporary_file_read(&(SizeCtx){
        .size = args->size, .file_temporary_file_pointer_other = &file, .at = args->at, .bytes_out = args->bytes});
}

void file_paging_temporary_left(FilePaged *paged)
{
    TemporaryFile file = {paged->temporary};
    command_line_temporary_file_let_go(&(FileTemporaryFileCtx){.file_temporary_file_pointer = &file});
    paged->temporary = 0ULL;
}

const unsigned char *file_paging_shadow_mapped(const FilePaged *paged, unsigned long long *size)
{
    return (paged->temporary != 0ULL) ? platform_handle_mapped(paged->temporary, size)
                                      : platform_file_mapped(paged->shadow, size);
}
