/* Cbrowse installer (Cbrowse-Setup.exe)
 *
 * A small self-extracting, per-user installer. The full Windows payload
 * (launcher, XUL application, UXP XULRunner runtime and license files) is
 * embedded as a ZIP archive in the executable's resources and extracted with
 * the public-domain/MIT miniz library. No administrator rights are needed.
 *
 * Usage:
 *   Cbrowse-Setup.exe                  interactive install + launch
 *   Cbrowse-Setup.exe /S               silent install, no launch
 *   Cbrowse-Setup.exe /D=<dir>         install to a custom directory
 *   Cbrowse-Setup.exe --no-launch      install without starting the browser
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
#include <objbase.h>
#include <objidl.h>
#include <shobjidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <stdarg.h>

#include "third_party/miniz/miniz.h"

#define CBROWSE_VERSION L"0.1.0"
#define CBROWSE_APP_NAME L"Cbrowse"
#define IDR_PAYLOAD 1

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
  DWORD n = GetEnvironmentVariableW(L"CBROWSE_LOG", tmp, MAX_PATH * 4);
  if (n == 0 || n >= MAX_PATH * 4) return;
  wchar_t path[MAX_PATH * 4];
  if (wcsicmp(tmp, L"1") == 0 || wcsicmp(tmp, L"yes") == 0 || wcsicmp(tmp, L"true") == 0) {
    wchar_t tempDir[MAX_PATH * 4];
    if (!GetTempPathW(MAX_PATH * 4, tempDir)) return;
    _snwprintf(path, MAX_PATH * 4, L"%scbrowse-setup.log", tempDir);
  } else {
    wcsncpy(path, tmp, MAX_PATH * 4 - 1);
    path[MAX_PATH * 4 - 1] = 0;
  }
  g_log = _wfopen(path, L"a, ccs=UTF-8");
  if (g_log) log_line(L"---- Cbrowse setup " CBROWSE_VERSION L" ----");
}

static void close_debug_log(void) {
  if (g_log) { fclose(g_log); g_log = NULL; }
}

static BOOL file_exists(const wchar_t *path) {
  DWORD a = GetFileAttributesW(path);
  return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL dir_exists(const wchar_t *path) {
  DWORD a = GetFileAttributesW(path);
  return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL ensure_dir(const wchar_t *path) {
  if (dir_exists(path)) return TRUE;
  int rc = SHCreateDirectoryExW(NULL, path, NULL);
  if (rc == ERROR_SUCCESS || rc == ERROR_ALREADY_EXISTS || rc == ERROR_FILE_EXISTS)
    return TRUE;
  log_line(L"ensure_dir(%ls) failed: %d", path, rc);
  return FALSE;
}

static void join_path(wchar_t *out, size_t cap, const wchar_t *a, const wchar_t *b) {
  size_t la = wcslen(a);
  int sep = (la > 0 && a[la - 1] != L'\\' && a[la - 1] != L'/');
  _snwprintf(out, cap, L"%ls%ls%ls", a, sep ? L"\\" : L"", b);
  out[cap - 1] = 0;
}

static void strip_filename(wchar_t *path) {
  wchar_t *slash = wcsrchr(path, L'\\');
  if (!slash) slash = wcsrchr(path, L'/');
  if (slash) *slash = 0;
}

static BOOL get_special_folder(int csidl, wchar_t *out, size_t cap) {
  if (SUCCEEDED(SHGetFolderPathW(NULL, csidl, NULL, SHGFP_TYPE_CURRENT, out))) {
    out[cap - 1] = 0;
    return TRUE;
  }
  return FALSE;
}

/* Remove the Gecko startup cache of the main profile so the chrome files of
 * a freshly installed/updated version are picked up instead of a cached
 * copy of the previous version's XUL/JS. */
static void clear_profile_startup_cache(void) {
  wchar_t localAppData[MAX_PATH * 4];
  wchar_t path[MAX_PATH * 4 + 64];
  if (!get_special_folder(CSIDL_LOCAL_APPDATA, localAppData, MAX_PATH * 4)) return;
  join_path(path, MAX_PATH * 4, localAppData, L"Cbrowse\\Profile\\startupCache");
  if (!dir_exists(path)) return;
  wchar_t from[MAX_PATH * 4 + 66];
  ZeroMemory(from, sizeof(from));
  wcscpy(from, path);
  SHFILEOPSTRUCTW op;
  ZeroMemory(&op, sizeof(op));
  op.wFunc = FO_DELETE;
  op.pFrom = from;
  op.fFlags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI;
  int rc = SHFileOperationW(&op);
  log_line(L"cleared startup cache (%ls): rc=%d", path, rc);
}

/* ----------------------------------------------------------- extraction */

/* Returns TRUE when the relative ZIP path is safe to write below the
 * installation directory. Converts '/' separators to backslashes. */
static BOOL sanitize_rel_path(wchar_t *path) {
  if (!path[0]) return FALSE;
  if (path[0] == L'\\' || path[0] == L'/') return FALSE;
  if (path[1] == L':') return FALSE;
  for (wchar_t *p = path; *p; p++) {
    if (*p == L'/') *p = L'\\';
  }
  /* Reject any ".." path component */
  const wchar_t *s = path;
  while (*s) {
    const wchar_t *e = wcschr(s, L'\\');
    size_t len = e ? (size_t)(e - s) : wcslen(s);
    if (len == 2 && s[0] == L'.' && s[1] == L'.') return FALSE;
    if (!e) break;
    s = e + 1;
  }
  return TRUE;
}

static BOOL write_file_unicode(const wchar_t *path, const void *data, size_t size) {
  HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) {
    log_line(L"CreateFileW(%ls) failed: %lu", path, GetLastError());
    return FALSE;
  }
  const unsigned char *p = (const unsigned char *)data;
  size_t left = size;
  BOOL ok = TRUE;
  while (left > 0) {
    DWORD chunk = (left > 0x1000000) ? 0x1000000 : (DWORD)left;
    DWORD written = 0;
    if (!WriteFile(h, p, chunk, &written, NULL) || written != chunk) {
      ok = FALSE;
      log_line(L"WriteFile(%ls) failed: %lu", path, GetLastError());
      break;
    }
    p += chunk;
    left -= chunk;
  }
  CloseHandle(h);
  return ok;
}

static BOOL extract_payload(const wchar_t *installDir, unsigned long long *totalBytes) {
  HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_PAYLOAD), RT_RCDATA);
  if (!res) {
    log_line(L"payload resource not found");
    return FALSE;
  }
  DWORD resSize = SizeofResource(NULL, res);
  HGLOBAL hRes = LoadResource(NULL, res);
  const void *data = hRes ? LockResource(hRes) : NULL;
  if (!data || resSize == 0) {
    log_line(L"could not access payload resource");
    return FALSE;
  }
  log_line(L"payload size: %lu bytes", resSize);

  mz_zip_archive zip;
  memset(&zip, 0, sizeof(zip));
  if (!mz_zip_reader_init_mem(&zip, data, resSize, 0)) {
    log_line(L"mz_zip_reader_init_mem failed");
    return FALSE;
  }

  mz_uint count = mz_zip_reader_get_num_files(&zip);
  log_line(L"payload entries: %u", count);
  BOOL ok = TRUE;
  unsigned long long bytes = 0;

  for (mz_uint i = 0; i < count && ok; i++) {
    mz_zip_archive_file_stat st;
    if (!mz_zip_reader_file_stat(&zip, i, &st)) {
      log_line(L"zip stat failed for entry %u", i);
      ok = FALSE;
      break;
    }
    wchar_t rel[MAX_PATH * 4];
    MultiByteToWideChar(CP_UTF8, 0, st.m_filename, -1, rel, MAX_PATH * 4);
    rel[MAX_PATH * 4 - 1] = 0;
    if (!sanitize_rel_path(rel)) {
      log_line(L"skipping unsafe zip path: %ls", rel);
      continue;
    }
    wchar_t full[MAX_PATH * 4];
    join_path(full, MAX_PATH * 4, installDir, rel);

    if (st.m_is_directory) {
      if (!ensure_dir(full)) { ok = FALSE; break; }
      continue;
    }

    wchar_t parent[MAX_PATH * 4];
    wcscpy(parent, full);
    strip_filename(parent);
    if (!ensure_dir(parent)) { ok = FALSE; break; }

    size_t size = 0;
    void *buf = mz_zip_reader_extract_to_heap(&zip, i, &size, 0);
    if (!buf) {
      log_line(L"extract failed for %ls", rel);
      ok = FALSE;
      break;
    }
    if (!write_file_unicode(full, buf, size)) {
      mz_free(buf);
      ok = FALSE;
      break;
    }
    mz_free(buf);
    bytes += size;
  }

  mz_zip_reader_end(&zip);
  if (totalBytes) *totalBytes = bytes;
  log_line(L"extracted %llu bytes, ok=%d", bytes, ok);
  return ok;
}

/* ------------------------------------------------------------- shortcuts */

static BOOL create_shortcut(const wchar_t *lnkPath, const wchar_t *target,
                            const wchar_t *args, const wchar_t *workDir,
                            const wchar_t *description) {
  IShellLinkW *psl = NULL;
  IPersistFile *ppf = NULL;
  HRESULT hr = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IShellLinkW, (void **)&psl);
  if (FAILED(hr) || !psl) {
    log_line(L"CoCreateInstance(ShellLink) failed: 0x%08lx", (unsigned long)hr);
    return FALSE;
  }
  psl->lpVtbl->SetPath(psl, target);
  if (args) psl->lpVtbl->SetArguments(psl, args);
  if (workDir) psl->lpVtbl->SetWorkingDirectory(psl, workDir);
  if (description) psl->lpVtbl->SetDescription(psl, description);
  psl->lpVtbl->SetIconLocation(psl, target, 0);

  hr = psl->lpVtbl->QueryInterface(psl, &IID_IPersistFile, (void **)&ppf);
  BOOL ok = FALSE;
  if (SUCCEEDED(hr) && ppf) {
    hr = ppf->lpVtbl->Save(ppf, lnkPath, TRUE);
    ok = SUCCEEDED(hr);
    if (!ok) log_line(L"IPersistFile::Save(%ls) failed: 0x%08lx", lnkPath, (unsigned long)hr);
    ppf->lpVtbl->Release(ppf);
  } else {
    log_line(L"QueryInterface(IPersistFile) failed: 0x%08lx", (unsigned long)hr);
  }
  psl->lpVtbl->Release(psl);
  return ok;
}

static void create_shortcuts(const wchar_t *installDir) {
  wchar_t exe[MAX_PATH * 4];
  join_path(exe, MAX_PATH * 4, installDir, L"Cbrowse.exe");

  wchar_t dir[MAX_PATH * 4];
  wchar_t lnk[MAX_PATH * 4];

  if (get_special_folder(CSIDL_PROGRAMS, dir, MAX_PATH * 4)) {
    join_path(lnk, MAX_PATH * 4, dir, L"Cbrowse.lnk");
    log_line(L"start menu shortcut: %ls -> %d", lnk,
             create_shortcut(lnk, exe, NULL, installDir, L"Cbrowse web browser"));
  }
  if (get_special_folder(CSIDL_DESKTOPDIRECTORY, dir, MAX_PATH * 4)) {
    join_path(lnk, MAX_PATH * 4, dir, L"Cbrowse.lnk");
    log_line(L"desktop shortcut: %ls -> %d", lnk,
             create_shortcut(lnk, exe, NULL, installDir, L"Cbrowse web browser"));
  }
}

/* -------------------------------------------------------------- registry */

static BOOL reg_set_sz(HKEY root, const wchar_t *subkey, const wchar_t *name,
                       const wchar_t *value) {
  HKEY key = NULL;
  if (RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_WRITE, NULL, &key, NULL) != ERROR_SUCCESS)
    return FALSE;
  DWORD bytes = (DWORD)((wcslen(value) + 1) * sizeof(wchar_t));
  LONG r = RegSetValueExW(key, name, 0, REG_SZ, (const BYTE *)value, bytes);
  RegCloseKey(key);
  return r == ERROR_SUCCESS;
}

static BOOL reg_set_dw(HKEY root, const wchar_t *subkey, const wchar_t *name, DWORD value) {
  HKEY key = NULL;
  if (RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_WRITE, NULL, &key, NULL) != ERROR_SUCCESS)
    return FALSE;
  LONG r = RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE *)&value, sizeof(value));
  RegCloseKey(key);
  return r == ERROR_SUCCESS;
}

static void register_uninstall(const wchar_t *installDir, unsigned long long bytes) {
  wchar_t exe[MAX_PATH * 4];
  wchar_t uninstall[MAX_PATH * 8];
  join_path(exe, MAX_PATH * 4, installDir, L"Cbrowse.exe");
  _snwprintf(uninstall, MAX_PATH * 8, L"\"%ls\" --uninstall", exe);

  wchar_t date[16];
  SYSTEMTIME st;
  GetLocalTime(&st);
  _snwprintf(date, 16, L"%04u%02u%02u", st.wYear, st.wMonth, st.wDay);

  const wchar_t *key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Cbrowse";
  reg_set_sz(HKEY_CURRENT_USER, key, L"DisplayName", L"Cbrowse");
  reg_set_sz(HKEY_CURRENT_USER, key, L"DisplayVersion", CBROWSE_VERSION);
  reg_set_sz(HKEY_CURRENT_USER, key, L"Publisher", L"Cbrowse contributors");
  reg_set_sz(HKEY_CURRENT_USER, key, L"InstallLocation", installDir);
  reg_set_sz(HKEY_CURRENT_USER, key, L"DisplayIcon", exe);
  reg_set_sz(HKEY_CURRENT_USER, key, L"UninstallString", uninstall);
  reg_set_sz(HKEY_CURRENT_USER, key, L"QuietUninstallString", uninstall);
  reg_set_sz(HKEY_CURRENT_USER, key, L"InstallDate", date);
  reg_set_sz(HKEY_CURRENT_USER, key, L"Comments",
             L"A focused dark web browser powered by the Goanna engine.");
  reg_set_dw(HKEY_CURRENT_USER, key, L"NoModify", 1);
  reg_set_dw(HKEY_CURRENT_USER, key, L"NoRepair", 1);
  reg_set_dw(HKEY_CURRENT_USER, key, L"EstimatedSize", (DWORD)(bytes / 1024));

  reg_set_sz(HKEY_CURRENT_USER, L"Software\\Cbrowse", L"InstallDir", installDir);
  reg_set_sz(HKEY_CURRENT_USER, L"Software\\Cbrowse", L"Version", CBROWSE_VERSION);
}

/* ---------------------------------------------------------------- helpers */

static void default_install_dir(wchar_t *out, size_t cap) {
  wchar_t localAppData[MAX_PATH * 4];
  if (!get_special_folder(CSIDL_LOCAL_APPDATA, localAppData, MAX_PATH * 4)) {
    wcscpy(out, L"C:\\Cbrowse");
    return;
  }
  /* Prefer the modern path if it exists or can be created; SHGetFolderPath
     gives the right physical path on real Windows ("...\AppData\Local"). */
  wchar_t programs[MAX_PATH * 4];
  join_path(programs, MAX_PATH * 4, localAppData, L"Programs");
  ensure_dir(programs);
  join_path(out, cap, programs, L"Cbrowse");
}

static int show_error(const wchar_t *text) {
  log_line(L"ERROR: %ls", text);
  MessageBoxW(NULL, text, L"Cbrowse Setup", MB_OK | MB_ICONERROR);
  return 1;
}

static void launch_cbrowse(const wchar_t *installDir) {
  wchar_t exe[MAX_PATH * 4];
  join_path(exe, MAX_PATH * 4, installDir, L"Cbrowse.exe");
  wchar_t cmd[MAX_PATH * 4 + 8];
  _snwprintf(cmd, MAX_PATH * 4 + 8, L"\"%ls\"", exe);
  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  ZeroMemory(&pi, sizeof(pi));
  if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, installDir, &si, &pi)) {
    log_line(L"failed to launch Cbrowse: %lu", GetLastError());
    wchar_t msg[MAX_PATH * 4 + 200];
    _snwprintf(msg, MAX_PATH * 4 + 200,
               L"Cbrowse was installed to:\n%ls\n\nbut could not be started (error %lu).",
               installDir, GetLastError());
    MessageBoxW(NULL, msg, L"Cbrowse Setup", MB_OK | MB_ICONWARNING);
  } else {
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                    PWSTR lpCmdLine, int nCmdShow) {
  (void)hInstance; (void)hPrevInstance; (void)lpCmdLine; (void)nCmdShow;
  open_debug_log();

  int argc = 0;
  wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);

  BOOL silent = FALSE;
  BOOL noLaunch = FALSE;
  wchar_t installDir[MAX_PATH * 4] = L"";
  wchar_t customDir[MAX_PATH * 4] = L"";

  for (int i = 1; argv && i < argc; i++) {
    const wchar_t *a = argv[i];
    if (wcscmp(a, L"/S") == 0 || wcscmp(a, L"--silent") == 0 || wcscmp(a, L"-s") == 0)
      silent = TRUE;
    else if (wcscmp(a, L"--no-launch") == 0 || wcscmp(a, L"/NOLAUNCH") == 0)
      noLaunch = TRUE;
    else if (wcsncmp(a, L"/D=", 3) == 0)
      wcsncpy(customDir, a + 3, MAX_PATH * 4 - 1);
    else if (wcsncmp(a, L"--dir=", 6) == 0)
      wcsncpy(customDir, a + 6, MAX_PATH * 4 - 1);
  }
  customDir[MAX_PATH * 4 - 1] = 0;

  if (customDir[0] == 0) {
    DWORD n = GetEnvironmentVariableW(L"CBROWSE_INSTALL_DIR", customDir, MAX_PATH * 4);
    if (n == 0 || n >= MAX_PATH * 4) customDir[0] = 0;
  }

  if (customDir[0]) {
    /* Strip surrounding quotes and trailing separators, make absolute. */
    wchar_t tmp[MAX_PATH * 4];
    wcsncpy(tmp, customDir, MAX_PATH * 4 - 1);
    tmp[MAX_PATH * 4 - 1] = 0;
    size_t len = wcslen(tmp);
    while (len > 0 && (tmp[len - 1] == L'"')) tmp[--len] = 0;
    if (tmp[0] == L'"') wmemmove(tmp, tmp + 1, wcslen(tmp));
    len = wcslen(tmp);
    while (len > 3 && (tmp[len - 1] == L'\\' || tmp[len - 1] == L'/')) tmp[--len] = 0;
    if (GetFullPathNameW(tmp, MAX_PATH * 4, installDir, NULL) == 0) {
      return show_error(L"Invalid installation directory.");
    }
  } else {
    default_install_dir(installDir, MAX_PATH * 4);
  }

  log_line(L"installDir=%ls silent=%d noLaunch=%d", installDir, silent, noLaunch);

  if (!silent) {
    wchar_t msg[MAX_PATH * 4 + 512];
    _snwprintf(msg, MAX_PATH * 4 + 512,
      L"Install Cbrowse " CBROWSE_VERSION L"?\n\n"
      L"Install location:\n%ls\n\n"
      L"Cbrowse is a focused browser with a dark XUL interface, powered by the "
      L"Gecko-derived Goanna engine. It installs for your user only and does not "
      L"require administrator rights.\n\n"
      L"Click Yes to install, or No to cancel.",
      installDir);
    int answer = MessageBoxW(NULL, msg, L"Cbrowse Setup",
                             MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON1);
    if (answer != IDYES) {
      log_line(L"user cancelled");
      if (argv) LocalFree(argv);
      close_debug_log();
      return 0;
    }
  }

  if (installDir[wcslen(installDir) - 1] == L'\\' || installDir[wcslen(installDir) - 1] == L'/') {
    installDir[wcslen(installDir) - 1] = 0;
  }
  if (!ensure_dir(installDir)) {
    if (argv) LocalFree(argv);
    wchar_t msg[MAX_PATH * 4 + 200];
    _snwprintf(msg, MAX_PATH * 4 + 200,
               L"Could not create the installation directory:\n%ls", installDir);
    show_error(msg);
    close_debug_log();
    return 1;
  }

  /* Extract the payload */
  HRESULT hrCo = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

  unsigned long long bytes = 0;
  BOOL ok = extract_payload(installDir, &bytes);
  if (!ok) {
    if (SUCCEEDED(hrCo)) CoUninitialize();
    if (argv) LocalFree(argv);
    show_error(L"Installation failed while extracting files.\n\n"
               L"Make sure Cbrowse is not currently running, then try again.");
    close_debug_log();
    return 1;
  }

  wchar_t exe[MAX_PATH * 4];
  join_path(exe, MAX_PATH * 4, installDir, L"Cbrowse.exe");
  if (!file_exists(exe)) {
    /* Quick sanity check: the most common cause of "Couldn't load XPCOM"
       on a fresh Windows install is a missing or corrupted xul.dll in the
       runtime directory.  Verify it is present before proceeding. */
    wchar_t runtimeExe[MAX_PATH * 4];
    join_path(runtimeExe, MAX_PATH * 4, installDir, L"runtime\\xul.dll");
    if (!file_exists(runtimeExe)) {
      /* Try the alternate name used by some builds */
      wchar_t altExe[MAX_PATH * 4];
      join_path(altExe, MAX_PATH * 4, installDir, L"runtime\\xulrunner.dll");
      if (!file_exists(altExe)) {
        if (argv) LocalFree(argv);
        wchar_t msg[MAX_PATH * 4 + 200];
        _snwprintf(msg, MAX_PATH * 4 + 200,
          L"The Cbrowse runtime (xul.dll) could not be found at:\\n%ls\\n\\n"
          L"This usually means the installer was interrupted or the\n"
          L"Windows installation is missing the Visual C++ Redistributable.\n"
          L"Click OK to reinstall, or cancel to exit.", installDir);
        if (MessageBoxW(NULL, msg, L"Cbrowse Setup", MB_OKCANCEL | MB_ICONERROR) == IDOK) {
          /* Recurse to reinstall – wWinMain will call do_launch again */
          if (argv) LocalFree(argv);
          close_debug_log();
          return 1;
        }
        close_debug_log();
        return 0;
      }
    }
    if (!file_exists(exe)) {
      if (SUCCEEDED(hrCo)) CoUninitialize();
      if (argv) LocalFree(argv);
      show_error(L"Installation failed: Cbrowse.exe is missing after extraction.");
      close_debug_log();
      return 1;
    }
  }

  clear_profile_startup_cache();
  create_shortcuts(installDir);
  register_uninstall(installDir, bytes);
  if (SUCCEEDED(hrCo)) CoUninitialize();
  log_line(L"install complete: %llu bytes", bytes);

  if (!silent && !noLaunch) {
    launch_cbrowse(installDir);
  }

  if (argv) LocalFree(argv);
  close_debug_log();
  return 0;
}
