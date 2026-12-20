/* Run a curses probe in a real Windows pseudoconsole, including CI hosts
 * without an interactive user terminal.  This is a test-only launcher. */
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000006 /* Windows 10 1809 / ConPTY */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

struct capture {
    HANDLE output;
    char tail[8192];
    DWORD used;
};

static DWORD WINAPI
read_output(LPVOID arg)
{
    struct capture *c = arg;
    char buf[2048];
    DWORD n, excess;
    while (ReadFile(c->output, buf, sizeof buf, &n, NULL) && n) {
        /* Drain continually so the pseudoconsole cannot block on output. */
        if (c->used + n > sizeof c->tail) {
            excess = c->used + n - sizeof c->tail;
            memmove(c->tail, c->tail + excess, c->used - excess);
            c->used -= excess;
        }
        memcpy(c->tail + c->used, buf, n);
        c->used += n;
    }
    return 0;
}

int
wmain(int argc, wchar_t **argv)
{
    HANDLE in_read = NULL, in_write = NULL, out_read = NULL, out_write = NULL;
    HANDLE reader = NULL;
    HPCON console = NULL;
    COORD size = {80, 24};
    STARTUPINFOEXW si;
    PROCESS_INFORMATION pi;
    SIZE_T bytes = 0;
    LPPROC_THREAD_ATTRIBUTE_LIST list = NULL;
    struct capture cap;
    wchar_t path[32768], *cmd = NULL;
    DWORD n, status = 1, wait;
    HRESULT hr;
    int list_ready = 0, result = 1;

    memset(&si, 0, sizeof si);
    memset(&pi, 0, sizeof pi);
    memset(&cap, 0, sizeof cap);
    si.StartupInfo.cb = sizeof si;
    if (argc != 2) {
        fputs("usage: conpty_probe.exe probe.exe\n", stderr);
        return 1;
    }
    n = GetFullPathNameW(argv[1], 32768, path, NULL);
    if (!n || n >= 32766) goto done;
    cmd = malloc(((size_t)n + 3) * sizeof *cmd);
    if (!cmd) goto done;
    swprintf(cmd, (size_t)n + 3, L"\"%ls\"", path);
    if (!CreatePipe(&in_read, &in_write, NULL, 0) ||
        !CreatePipe(&out_read, &out_write, NULL, 0)) goto done;
    hr = CreatePseudoConsole(size, in_read, out_write, 0, &console);
    if (FAILED(hr)) {
        fprintf(stderr, "CreatePseudoConsole failed: 0x%08lx\n", (unsigned long)hr);
        goto done;
    }
    CloseHandle(in_read); in_read = NULL;
    CloseHandle(out_write); out_write = NULL;
    cap.output = out_read;
    reader = CreateThread(NULL, 0, read_output, &cap, 0, NULL);
    if (!reader) goto done;
    InitializeProcThreadAttributeList(NULL, 1, 0, &bytes);
    if (!bytes) goto done;
    list = malloc(bytes);
    if (!list || !InitializeProcThreadAttributeList(list, 1, 0, &bytes))
        goto done;
    list_ready = 1;
    if (!UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
                                   console, sizeof console, NULL, NULL))
        goto done;
    si.lpAttributeList = list;
    /* Match Rogue's VT truecolor initialization. No input is required. */
    SetEnvironmentVariableW(L"PDC_VT", L"RGB");
    if (!CreateProcessW(path, cmd, NULL, NULL, FALSE,
                        EXTENDED_STARTUPINFO_PRESENT, NULL, NULL,
                        &si.StartupInfo, &pi)) {
        fprintf(stderr, "CreateProcessW failed: %lu\n", GetLastError());
        goto done;
    }
    wait = WaitForSingleObject(pi.hProcess, 30000);
    if (wait != WAIT_OBJECT_0) {
        fputs("ConPTY probe did not finish\n", stderr);
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
        goto done;
    }
    if (GetExitCodeProcess(pi.hProcess, &status) && status == 0)
        result = 0;
done:
    if (pi.hThread) CloseHandle(pi.hThread);
    if (pi.hProcess) CloseHandle(pi.hProcess);
    if (list_ready) DeleteProcThreadAttributeList(list);
    free(list);
    free(cmd);
    if (in_read) CloseHandle(in_read);
    if (out_write) CloseHandle(out_write);
    if (in_write) CloseHandle(in_write);
    /* Keep draining while ClosePseudoConsole flushes the final frame. */
    if (console) {
        if (reader) ClosePseudoConsole(console);
        else {
            /* No reader was created: break the output pipe before close. */
            if (out_read) { CloseHandle(out_read); out_read = NULL; }
            ClosePseudoConsole(console);
        }
    }
    if (reader) {
        if (WaitForSingleObject(reader, 5000) != WAIT_OBJECT_0) {
            CancelSynchronousIo(reader);
            if (WaitForSingleObject(reader, 5000) != WAIT_OBJECT_0) {
                fputs("ConPTY output reader did not finish\n", stderr);
                return 1;
            }
        }
        CloseHandle(reader);
    }
    if (out_read) CloseHandle(out_read);
    if (result) {
        fprintf(stderr, "ConPTY probe FAIL (exit %lu)\n", status);
        if (cap.used) fwrite(cap.tail, 1, cap.used, stderr);
        fputc('\n', stderr);
    } else puts("ConPTY probe PASS");
    return result;
}
