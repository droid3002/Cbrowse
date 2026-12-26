/* Cbrowse launcher (Cbrowse.exe)
 *
 * Locates the bundled UXP XULRunner runtime and the Cbrowse XUL application,
 * prepares a per-user profile directory and starts the browser.
 *
 * Also implements "--uninstall" used by the Windows "Apps & features" entry.
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WINVER
#define WINVER 0x0600
#endif

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#define CBROWSE_VERSION L"0.1.0"
#define CBROWSE_APP_NAME L"Cbrowse"

#ifndef CSIDL_LOCAL_APPDATA
#define CSIDL_LOCAL_APPDATA 0x001c
#endif

static wchar_t g_exePath[MAX_PATH * 8];
static wchar_t g_exeDir[MAX_PATH * 8];
static FILE *g_log = NULL;

static void log_line(const wchar_t *fmt, ...) {
  if (!g_log) return;
  va_list ap;
  va_start(ap, fmt);
  vfwprintf(g_log, fmt, ap);
  va_end(ap);
  fputwc(L'\n', g_log);
  fflush(g_log);
}

static void open_debug_log(void) {
  wchar_t tmp[MAX_PATH * 4];
  wchar_t path[MAX_PATH * 4];
  DWORD n = GetEnvironmentVariableW(L"CBROWSE_LOG", tmp, MAX_PATH * 4);
  if (n == 0 || n >= MAX_PATH * 4) return;
  if (wcsicmp(tmp, L"1") == 0 || wcsicmp(tmp, L"yes") == 0 || wcsicmp(tmp, L"true") == 0) {
    wchar_t tempDir[MAX_PATH * 4];
    if (!GetTempPathW(MAX_PATH * 4, tempDir)) return;
    _snwprintf(path, MAX_PATH * 4, L"%scbrowse-launcher.log", tempDir);
  } else {
    wcsncpy(path, tmp, MAX_PATH * 4 - 1);
    path[MAX_PATH * 4 - 1] = 0;
  }
  g_log = _wfopen(path, L"a, ccs=UTF-8");
  if (g_log) log_line(L"---- Cbrowse launcher " CBROWSE_VERSION L" ----");
}

static void close_debug_log(void) {
  if (g_log) {
    fclose(g_log);
    g_log = NULL;
  }
}

static BOOL file_exists(const wchar_t *path) {
  DWORD attrs = GetFileAttributesW(path);
  return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL dir_exists(const wchar_t *path) {
  DWORD attrs = GetFileAttributesW(path);
  return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static void strip_last_component(wchar_t *path) {
  wchar_t *slash = wcsrchr(path, L'\\');
  if (!slash) slash = wcsrchr(path, L'/');
  if (slash) *slash = 0;
}

static BOOL ensure_dir(const wchar_t *path) {
  if (dir_exists(path)) return TRUE;
  int rc = SHCreateDirectoryExW(NULL, path, NULL);
  if (rc == ERROR_SUCCESS || rc == ERROR_ALREADY_EXISTS || rc == ERROR_FILE_EXISTS)
    return TRUE;
  log_line(L"ensure_dir(%ls) failed: %d", path, rc);
  return FALSE;
}

static BOOL get_special_folder(int csidl, wchar_t *out, size_t cap) {
  if (SUCCEEDED(SHGetFolderPathW(NULL, csidl, NULL, SHGFP_TYPE_CURRENT, out))) {
    out[cap - 1] = 0;
    return TRUE;
  }
  return FALSE;
}

/* Append one quoted argument to a Windows command line. */
static void append_quoted(wchar_t *buf, size_t cap, const wchar_t *arg) {
  size_t len = wcslen(buf);
  if (len + 2 >= cap) return;
  if (len > 0) buf[len++] = L' ';
  buf[len++] = L'"';
  const wchar_t *p = arg;
  while (*p) {
    size_t bs = 0;
    while (*p == L'\\') { bs++; p++; }
    if (*p == L'"') {
      while (bs-- > 0 && len + 2 < cap) buf[len++] = L'\\';
      if (len + 3 < cap) { buf[len++] = L'\\'; buf[len++] = L'"'; }
      p++;
    } else if (*p == 0) {
      while (bs-- > 0 && len + 2 < cap) buf[len++] = L'\\';
    } else {
      while (bs-- > 0 && len + 1 < cap) buf[len++] = L'\\';
      if (len + 1 < cap) buf[len++] = *p;
      p++;
    }
  }
  if (len + 1 < cap) buf[len++] = L'"';
  buf[len] = 0;
}

static int show_error(const wchar_t *text) {
  log_line(L"ERROR: %ls", text);
  MessageBoxW(NULL, text, CBROWSE_APP_NAME, MB_OK | MB_ICONERROR);
  return 1;
}

/* Build a path inside a base directory. */
static void join_path(wchar_t *out, size_t cap, const wchar_t *a, const wchar_t *b) {
  size_t la = wcslen(a);
  int need_sep = (la > 0 && a[la - 1] != L'\\' && a[la - 1] != L'/');
  _snwprintf(out, cap, L"%ls%ls%ls", a, need_sep ? L"\\" : L"", b);
  out[cap - 1] = 0;
}

/* --------------------------------------------------------------- uninstall */

static BOOL delete_file_quiet(const wchar_t *path) {
  BOOL ok = DeleteFileW(path);
  log_line(L"delete file %ls -> %d", path, ok);
  return ok;
}

static void remove_shortcuts(void) {
  wchar_t dir[MAX_PATH * 4];
  wchar_t path[MAX_PATH * 4];

  if (get_special_folder(CSIDL_PROGRAMS, dir, MAX_PATH * 4)) {
    join_path(path, MAX_PATH * 4, dir, L"Cbrowse.lnk");
    delete_file_quiet(path);
    join_path(path, MAX_PATH * 4, dir, L"Cbrowse");
    RemoveDirectoryW(path);
  }
  if (get_special_folder(CSIDL_DESKTOPDIRECTORY, dir, MAX_PATH * 4)) {
    join_path(path, MAX_PATH * 4, dir, L"Cbrowse.lnk");
    delete_file_quiet(path);
  }
  if (get_special_folder(CSIDL_STARTMENU, dir, MAX_PATH * 4)) {
    join_path(path, MAX_PATH * 4, dir, L"Programs\\Cbrowse.lnk");
    delete_file_quiet(path);
  }
}

static void remove_registry_entries(void) {
  static const wchar_t *const keys[] = {
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Cbrowse",
    L"Software\\Cbrowse",
    L"Software\\CbrowseSetup",
  };
  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
    LONG rc1 = RegDeleteTreeW(HKEY_CURRENT_USER, keys[i]);
    LONG rc2 = RegDeleteKeyW(HKEY_CURRENT_USER, keys[i]);
    log_line(L"registry delete %ls: 0x%lx / 0x%lx", keys[i],
             (unsigned long)rc1, (unsigned long)rc2);
  }
}

static int do_uninstall(BOOL silent) {
  if (!silent) {
    int answer = MessageBoxW(NULL,
      L"Uninstall Cbrowse from this computer?\n\n"
      L"Your browsing profile (history and cookies) will also be removed.",
      L"Uninstall Cbrowse", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
    if (answer != IDYES) return 0;
  }

  log_line(L"uninstalling from %ls", g_exeDir);
  remove_shortcuts();
  remove_registry_entries();

  /* Remove the install directory and the per-user data directory once this
     executable has exited. */
  wchar_t localAppData[MAX_PATH * 4];
  wchar_t dataDir[MAX_PATH * 4] = L"";
  if (get_special_folder(CSIDL_LOCAL_APPDATA, localAppData, MAX_PATH * 4)) {
    join_path(dataDir, MAX_PATH * 4, localAppData, L"Cbrowse");
  }

  wchar_t cmd[MAX_PATH * 16];
  _snwprintf(cmd, MAX_PATH * 16,
    L"cmd.exe /c \"\"%ls\\ping.exe\" -n 3 127.0.0.1 >nul & "
    L"rmdir /s /q \"%ls\" & ",
    L"C:\\Windows\\System32", g_exeDir);
  if (dataDir[0]) {
    size_t l = wcslen(cmd);
    _snwprintf(cmd + l, MAX_PATH * 16 - l,
      L"rmdir /s /q \"%ls\"\"", dataDir);
  } else {
    size_t l = wcslen(cmd);
    _snwprintf(cmd + l, MAX_PATH * 16 - l, L"\"");
  }
  log_line(L"cleanup command: %ls", cmd);

  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  ZeroMemory(&pi, sizeof(pi));
  BOOL ok = CreateProcessW(NULL, cmd, NULL, NULL, FALSE,
                           CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
  if (ok) {
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  } else {
    log_line(L"CreateProcess cleanup failed: %lu", GetLastError());
  }
  return 0;
}

/* ----------------------------------------------------------- normal launch */

static int do_launch(int argc, wchar_t **argv) {
  wchar_t runtimeDir[MAX_PATH * 8];
  wchar_t stub[MAX_PATH * 8];
  wchar_t appIni[MAX_PATH * 8];
  wchar_t profileDir[MAX_PATH * 8];
  wchar_t localAppData[MAX_PATH * 4];

  join_path(runtimeDir, MAX_PATH * 8, g_exeDir, L"runtime");
  join_path(stub, MAX_PATH * 8, runtimeDir, L"xulrunner-stub.exe");
  join_path(appIni, MAX_PATH * 8, g_exeDir, L"app\\application.ini");

  /* Development fallback: stub next to the launcher. */
  if (!file_exists(stub)) {
    wchar_t altStub[MAX_PATH * 8];
    join_path(altStub, MAX_PATH * 8, g_exeDir, L"xulrunner-stub.exe");
    if (file_exists(altStub)) {
      wcscpy(stub, altStub);
      wcscpy(runtimeDir, g_exeDir);
    }
  }

  log_line(L"exeDir=%ls", g_exeDir);
  log_line(L"stub=%ls exists=%d", stub, file_exists(stub));
  log_line(L"appIni=%ls exists=%d", appIni, file_exists(appIni));

  if (!file_exists(stub)) {
    return show_error(L"Cbrowse could not find its browser engine (runtime\\xulrunner-stub.exe).\n\n"
                      L"Please reinstall Cbrowse.");
  }
  if (!file_exists(appIni)) {
    return show_error(L"Cbrowse could not find its application files (app\\application.ini).\n\n"
                      L"Please reinstall Cbrowse.");
  }

  if (!get_special_folder(CSIDL_LOCAL_APPDATA, localAppData, MAX_PATH * 4)) {
    wchar_t userProfile[MAX_PATH * 4];
    if (get_special_folder(CSIDL_PROFILE, userProfile, MAX_PATH * 4)) {
      join_path(localAppData, MAX_PATH * 4, userProfile, L"AppData\\Local");
    } else {
      wcscpy(localAppData, g_exeDir);
    }
  }

  /* Which profile to use:
     - the first running instance takes the main profile;
     - additional instances launched while Cbrowse is running get a small
       isolated guest profile so the user can open several independent
       windows without hitting Gecko's single-profile lock. */
  wchar_t dataRoot[MAX_PATH * 8];
  join_path(dataRoot, MAX_PATH * 8, localAppData, L"Cbrowse");
  ensure_dir(dataRoot);

  static HANDLE profileMutex = NULL;
  profileMutex = CreateMutexW(NULL, TRUE, L"Local\\CbrowseMainProfileLock");
  BOOL alreadyRunning = profileMutex && GetLastError() == ERROR_ALREADY_EXISTS;
  if (profileMutex) ReleaseMutex(profileMutex);

  if (alreadyRunning) {
    wchar_t guestName[64];
    _snwprintf(guestName, 64, L"Guest-%lu", (unsigned long)GetCurrentProcessId());
    join_path(profileDir, MAX_PATH * 8, dataRoot, L"Profiles");
    ensure_dir(profileDir);
    wchar_t guestDir[MAX_PATH * 8];
    join_path(guestDir, MAX_PATH * 8, profileDir, guestName);
    wcscpy(profileDir, guestDir);
  } else {
    join_path(profileDir, MAX_PATH * 8, dataRoot, L"Profile");
  }
  ensure_dir(profileDir);
  log_line(L"profileDir=%ls (guest=%d)", profileDir, alreadyRunning);

  /* Build the command line for xulrunner-stub.exe */
  size_t cap = 32768;
  wchar_t *cmd = (wchar_t *)calloc(cap, sizeof(wchar_t));
  if (!cmd) return show_error(L"Out of memory.");
  cmd[0] = 0;
  append_quoted(cmd, cap, stub);
  append_quoted(cmd, cap, L"-app");
  append_quoted(cmd, cap, appIni);
  append_quoted(cmd, cap, L"-profile");
  append_quoted(cmd, cap, profileDir);

  /* Forward user supplied arguments (URLs, files, etc.), skipping our own
     special flags. */
  for (int i = 1; i < argc; i++) {
    if (wcscmp(argv[i], L"--uninstall") == 0 || wcscmp(argv[i], L"/uninstall") == 0)
      continue;
    if (wcscmp(argv[i], L"--silent") == 0 || wcscmp(argv[i], L"/S") == 0)
      continue;
    append_quoted(cmd, cap, argv[i]);
  }

  log_line(L"command=%ls", cmd);

  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  ZeroMemory(&pi, sizeof(pi));

  BOOL ok = CreateProcessW(stub, cmd, NULL, NULL, FALSE,
                           0, NULL, runtimeDir, &si, &pi);
  free(cmd);
  if (!ok) {
    wchar_t msg[512];
    _snwprintf(msg, 512, L"Cbrowse could not start its browser engine (error %lu).",
               (unsigned long)GetLastError());
    return show_error(msg);
  }

  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                    PWSTR lpCmdLine, int nCmdShow) {
  (void)hInstance; (void)hPrevInstance; (void)lpCmdLine; (void)nCmdShow;

  open_debug_log();

  DWORD n = GetModuleFileNameW(NULL, g_exePath, (DWORD)(MAX_PATH * 8));
  if (n == 0 || n >= MAX_PATH * 8) {
    close_debug_log();
    return show_error(L"Cbrowse could not determine its own location.");
  }
  wcscpy(g_exeDir, g_exePath);
  strip_last_component(g_exeDir);

  int argc = 0;
  wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);

  BOOL silent = FALSE;
  BOOL uninstall = FALSE;
  if (argv) {
    for (int i = 1; i < argc; i++) {
      if (wcscmp(argv[i], L"--uninstall") == 0 || wcscmp(argv[i], L"/uninstall") == 0)
        uninstall = TRUE;
      if (wcscmp(argv[i], L"--silent") == 0 || wcscmp(argv[i], L"/S") == 0 ||
          wcscmp(argv[i], L"--silent-uninstall") == 0)
        silent = TRUE;
    }
  }

  int rc;
  if (uninstall) rc = do_uninstall(silent);
  else rc = do_launch(argc, argv);

  if (argv) LocalFree(argv);
  close_debug_log();
  return rc;
}
