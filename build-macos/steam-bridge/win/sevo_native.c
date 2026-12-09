/*
 * sevo-native.exe — the Windows face of a native macOS game.
 *
 * The tool's toolmanifest.vdf names this exe as the prefix of a mapped game's
 * launch; Steam's Windows client never runs that prefix (it shell-opens the
 * game's .app instead), so run bare it only exits. The dock shim runs it as
 * `sevo-native.exe --wait <fd>` in the process Steam created for the game
 * (ntdll swaps it in for the program Steam asked for), once the game runs
 * under sevo-native-supervisor. It reads the pipe whose write end the
 * supervisor holds, the unix descriptor after --wait: the supervisor writes
 * the game's exit code there (a little-endian int32) as the session ends, and
 * this process exits with it at end-of-file, or with 1 when none came. Steam's
 * launch completes against this process, its tracking of the game is this
 * process's lifetime, and the run's result is this process's exit code.
 *
 * A 32-bit game's process (RPG Maker MV's Game.exe on the NW.js runner) can
 * only run a 32-bit main exe, so the same source is also built as
 * sevo-native32.exe and ntdll picks by the process's machine.
 *
 * Build: make native   (x86_64-w64-mingw32-gcc and i686-w64-mingw32-gcc)
 */
#include <windows.h>
#include <stdlib.h>
#include <string.h>

typedef long (__cdecl *fd_to_handle_fn)(int fd, unsigned int access, unsigned int attributes, HANDLE *handle);

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, LPWSTR command_line, int show) {
    (void)instance;
    (void)previous;
    (void)show;
    const wchar_t *wait = command_line ? wcsstr(command_line, L"--wait ") : NULL;
    if (!wait) return 0;
    int fd = _wtoi(wait + 7);
    if (fd <= 2) return 0;
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    fd_to_handle_fn to_handle = ntdll ? (fd_to_handle_fn)GetProcAddress(ntdll, "wine_server_fd_to_handle") : NULL;
    if (!to_handle) return 0;
    HANDLE pipe_end = NULL;
    if (to_handle(fd, GENERIC_READ, 0, &pipe_end) != 0 || !pipe_end) return 0;
    unsigned char code[4];
    DWORD got = 0, read = 0;
    char rest;
    while (got < sizeof code && ReadFile(pipe_end, code + got, sizeof code - got, &read, NULL) && read) got += read;
    while (ReadFile(pipe_end, &rest, 1, &read, NULL) && read) {}
    CloseHandle(pipe_end);
    if (got < sizeof code) return 1;
    return (int)(code[0] | (code[1] << 8) | (code[2] << 16) | ((unsigned)code[3] << 24));
}
