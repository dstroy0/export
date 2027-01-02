// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_picker.c: the picker of the system on Windows, its common item dialog: a file to open, a folder, or a file
// to save. It shows on the worker of a job ring in a single-threaded apartment, as the dialog must. The caller waits
#include "../../base/job_ring/job_workers.h"
#include "../../base/system_calls/system_calls.h"

#if defined(_WIN32)
#define NOMINMAX
#define COBJMACROS
#include <windows.h>

#include <shobjidl.h>

#if (defined(_WIN32))
// A pick: what the user picks, the chosen path and its capacity, and whether the user chose one
typedef struct
{
    unsigned int type;
    char *path;
    embed_word capacity;
    int chosen;
} Pick;
#endif

typedef struct
{
#if (defined(_WIN32))
    Pick *pick;
#endif
} WindowsPickerCtx;
// the dialog displayed, and the choice of the user written into the path of the pick as UTF-8
EMBED_INLINE void picker_show(const WindowsPickerCtx *args)
{
    const int saving = args->pick->type == PICK_SAVE;
    IFileDialog *dialog = EMBED_NULL;
    const HRESULT made = CoCreateInstance(saving ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, EMBED_NULL,
                                          CLSCTX_INPROC_SERVER, &IID_IFileDialog, (void **)&dialog);
    if (FAILED(made))
    {
        return;
    }
    FILEOPENDIALOGOPTIONS options = 0u;
    if ((args->pick->type == PICK_FOLDER) && SUCCEEDED(IFileDialog_GetOptions(dialog, &options)))
    {
        (void)IFileDialog_SetOptions(dialog, options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    }
    IShellItem *item = EMBED_NULL;
    if (SUCCEEDED(IFileDialog_Show(dialog, EMBED_NULL)) && SUCCEEDED(IFileDialog_GetResult(dialog, &item)))
    {
        wchar_t *pixel_width = EMBED_NULL;
        if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &pixel_width)))
        {
            // a capacity is far below what an int counts
            args->pick->chosen = WideCharToMultiByte(CP_UTF8, 0u, pixel_width, -1, args->pick->path,
                                                     (int)args->pick->capacity, EMBED_NULL, EMBED_NULL) > 0;
            CoTaskMemFree(pixel_width);
        }
        IShellItem_Release(item);
    }
    IFileDialog_Release(dialog);
}

// a pick as a job: the apartment of the worker entered, and the dialog displayed
static int picker_run(void *job)
{
    Pick *const pick = job;
    const HRESULT entered = CoInitializeEx(EMBED_NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (SUCCEEDED(entered))
    {
        EMBED_CALL(picker_show, WindowsPickerCtx, .pick = pick);
        CoUninitialize();
    }
    return 1;
}

// the job ring of the picks. Its one worker shows one dialog at a time
#define PICKS_SHIFT 2u
static EmbedTicketRingSlot s_pick_slots[1u << PICKS_SHIFT];
static JobWorkers s_pick_worker = JOB_WORKERS_INIT(picker_run, s_pick_slots, PICKS_SHIFT);

int platform_file_pick(const PathCapacityCtx *args)
{
    Pick pick = {args->type, args->path_out, args->capacity_bytes, 0};
    args->path_out[0] = '\0';
    if (job_workers_started(&s_pick_worker, 1u) == 0u)
    {
        return 0;
    }
    job_workers_waited(&s_pick_worker, job_workers_push(&s_pick_worker, &pick));
    return pick.chosen;
}
#endif
