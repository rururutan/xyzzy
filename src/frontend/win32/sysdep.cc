#include "stdafx.h"
#include "sysdep.h"
#include "vfs.h"
#include "resource.h"
#include "display-win32.h"

Win32Sysdep win32_sysdep;
Sysdep &sysdep = win32_sysdep;

Sysdep::Sysdep ()
{
  os_ver.dwOSVersionInfoSize = sizeof os_ver;
  GetVersionExW (&os_ver);

  init_wintype ();
  init_machine_type ();
  init_process_type ();

  GetCurrentDirectoryW (numberof (curdir), curdir);
  if (*curdir == '\\')
    {
      GetWindowsDirectoryW (curdir, numberof (curdir));
      WINFS::SetCurrentDirectory (curdir);
    }

  DWORD len = numberof (host_name);
  if (!GetComputerNameW (host_name, &len))
    *host_name = 0;

  process_id = GetCurrentProcessId ();

  hbr_white = GetStockObject (WHITE_BRUSH);
  hbr_black = GetStockObject (BLACK_BRUSH);
  hpen_white = GetStockObject (WHITE_PEN);
  hpen_black = GetStockObject (BLACK_PEN);

  perf_counter_present_p = QueryPerformanceFrequency ((LARGE_INTEGER *)&perf_freq);

  comctl32_version = get_dll_version ("comctl32.dll");
  shell32_version = get_dll_version ("shell32.dll");

  load_cursors ();
  hcur_current = hcur_arrow;
}

Win32Sysdep::Win32Sysdep ()
{
  hfont_ui = 0;
  hfont_ui90 = 0;
  hfont_ui270 = 0;

  hfont_ruler = 0;
  update_metrics (96);
  load_colors ();
}

void
Win32Sysdep::update_metrics (int dpi)
{
  if (hfont_ruler && bars.dpi == dpi)
    return;
  if (hfont_ui) DeleteObject (hfont_ui);
  if (hfont_ui90) DeleteObject (hfont_ui90);
  if (hfont_ui270) DeleteObject (hfont_ui270);
  hfont_ui = hfont_ui90 = hfont_ui270 = 0;
  bars = BarMetrics (dpi);
  load_settings ();
  HFONT next = bars.create_font (0, true);
  if (!next)
    return;
  if (hfont_ruler)
    DeleteObject (hfont_ruler);
  hfont_ruler = next;
  HDC hdc = GetDC (0);
  HGDIOBJ of = SelectObject (hdc, hfont_ruler);
  GetTextExtentPoint32W (hdc, L"0", 1, &ruler_ext);
  SelectObject (hdc, of);
  ReleaseDC (0, hdc);
}

Sysdep::~Sysdep ()
{
}

Win32Sysdep::~Win32Sysdep ()
{
  if (status_font) DeleteObject (status_font);
  if (hfont_ui)
    DeleteObject (hfont_ui);
  if (hfont_ui90)
    DeleteObject (hfont_ui90);
  if (hfont_ui270)
    DeleteObject (hfont_ui270);
  if (hfont_ruler)
    DeleteObject (hfont_ruler);
}

void
Sysdep::init_wintype ()
{
  switch (this->os_ver.dwPlatformId)
    {
    case VER_PLATFORM_WIN32s:
      wintype = WINTYPE_WIN32S;
      windows_name = "32s";
      windows_short_name = L"32s";
      break;

    case VER_PLATFORM_WIN32_WINDOWS:
      if (version () >= WIN98_VERSION)
        {
          wintype = WINTYPE_WINDOWS_98;
          if (version () >= WINME_VERSION)
            {
              windows_name = "Me";
              windows_short_name = L"wme";
            }
          else
            {
              windows_name = "98";
              windows_short_name = L"w98";
            }
        }
      else
        {
          wintype = WINTYPE_WINDOWS_95;
          windows_name = "95";
          windows_short_name = L"w95";
        }
      break;

    case VER_PLATFORM_WIN32_NT:
      if (Win5p ())
        {
          wintype = WINTYPE_WINDOWS_NT5;
          if (version () >= WINXP_VERSION)
            {
              windows_name = "XP";
              windows_short_name = L"wxp";
            }
          else
            {
              windows_name = "2000";
              windows_short_name = L"w2k";
            }
        }
      else if (Win6p ())
        {
          wintype = WINTYPE_WINDOWS_NT6;
          // 設定ファイルのパス (user-config-path) が変わるため wxp のままとする
          windows_short_name = L"wxp";
          if (version () >= WIN7_VERSION)
              windows_name = "7";
          else if (version () >= WIN8_VERSION)
              windows_name = "8";
          else
              windows_name = "Vista";
        }
      else
        {
          wintype = WINTYPE_WINDOWS_NT;
          windows_name = "NT";
          windows_short_name = L"wnt";
        }
      break;

    default:
      wintype = WINTYPE_UNKNOWN;
      windows_name = "(unknown)";
      windows_short_name = L"unk";
      break;
    }
}

void
Sysdep::init_machine_type ()
{
  SYSTEM_INFO info;
  GetNativeSystemInfo(&info);
  switch (info.wProcessorArchitecture)
    {
    case PROCESSOR_ARCHITECTURE_INTEL:
      machine_type = MACHINETYPE_X86;
      break;
    case PROCESSOR_ARCHITECTURE_AMD64:
      machine_type = MACHINETYPE_X64;
      break;
    case PROCESSOR_ARCHITECTURE_IA64:
      machine_type = MACHINETYPE_IA64;
      break;
    case PROCESSOR_ARCHITECTURE_UNKNOWN:
      machine_type = MACHINETYPE_UNKNOWN;
      break;
    }
}

void
Sysdep::init_process_type ()
{
  typedef BOOL (WINAPI *ISWOW64PROCESS) (HANDLE, PBOOL);
  ISWOW64PROCESS IsWow64Process = (ISWOW64PROCESS)GetProcAddress (GetModuleHandleW (L"kernel32"),
                                                                  "IsWow64Process");
  BOOL isWow64 = FALSE;
  if (!IsWow64Process || !IsWow64Process (GetCurrentProcess (), &isWow64))
    {
      process_type = PROCESSTYPE_UNKNOWN;
      return;
    }

  if (isWow64)
    process_type = PROCESSTYPE_WOW64;
  else
    process_type = PROCESSTYPE_NATIVE;
}

HFONT
Win32Sysdep::ui_font ()
{
  if (!hfont_ui)
    hfont_ui = bars.create_font (0, false);
  return hfont_ui;
}

HFONT
Win32Sysdep::ui_font90 ()
{
  if (!hfont_ui90)
    hfont_ui90 = bars.create_font (900, false);
  return hfont_ui90;
}

HFONT
Win32Sysdep::ui_font270 ()
{
  if (!hfont_ui270)
    hfont_ui270 = bars.create_font (2700, false);
  return hfont_ui270;
}

void
Win32Sysdep::load_colors ()
{
  btn_text = display_color (XCOLORREF (0, COLOR_BTNTEXT), editor_dark_mode ());
  btn_highlight = display_color (XCOLORREF (0, COLOR_BTNHIGHLIGHT), editor_dark_mode ());
  btn_shadow = display_color (XCOLORREF (0, COLOR_BTNSHADOW), editor_dark_mode ());
  btn_face = display_color (XCOLORREF (0, COLOR_BTNFACE), editor_dark_mode ());
  window_text = display_color (XCOLORREF (0, COLOR_WINDOWTEXT), editor_dark_mode ());
  window = display_color (XCOLORREF (0, COLOR_WINDOW), editor_dark_mode ());
  gray_text = display_color (XCOLORREF (0, COLOR_GRAYTEXT), editor_dark_mode ());
  highlight_text = display_color (XCOLORREF (0, COLOR_HIGHLIGHTTEXT), editor_dark_mode ());
  highlight = display_color (XCOLORREF (0, COLOR_HIGHLIGHT), editor_dark_mode ());
}

void
Sysdep::load_settings ()
{
  typedef int (WINAPI *metric_fn) (int, UINT);
  static metric_fn get_metric = (metric_fn)GetProcAddress (GetModuleHandleW (L"user32.dll"),
                                                          "GetSystemMetricsForDpi");
  auto metric = [] (int id) {
    int dpi = win32_sysdep.bars.dpi;
    return dpi && get_metric ? get_metric (id, dpi) : GetSystemMetrics (id);
  };
  border.cx = metric (SM_CXBORDER);
  border.cy = metric (SM_CYBORDER);

  dblclk.cx = GetSystemMetrics (SM_CXDOUBLECLK);
  dblclk.cy = GetSystemMetrics (SM_CYDOUBLECLK);

  vscroll = metric (SM_CXVSCROLL);
  hscroll = metric (SM_CYHSCROLL);

  if (Win4p ())
    {
      edge.cx = metric (SM_CXEDGE) * 2;
      edge.cy = metric (SM_CYEDGE) * 2;
    }
  else
    {
      edge.cx = 0;
      edge.cy = 0;
    }
}

void
Sysdep::load_cursors ()
{
  HINSTANCE hinst = GetModuleHandleW (0);
  hcur_arrow = LoadCursor (0, IDC_ARROW);
  hcur_revarrow = LoadCursor (hinst, MAKEINTRESOURCE (IDC_REVARROW));
  hcur_ibeam = LoadCursor (0, IDC_IBEAM);
  hcur_wait = LoadCursor (0, IDC_WAIT);
  hcur_sizewe = LoadCursor (hinst, MAKEINTRESOURCE (IDC_SPLITH));
  hcur_sizens = LoadCursor (hinst, MAKEINTRESOURCE (IDC_SPLITV));
}

#ifndef DLLVER_PLATFORM_WINDOWS

typedef struct _DllVersionInfo
{
  DWORD cbSize;
  DWORD dwMajorVersion;
  DWORD dwMinorVersion;
  DWORD dwBuildNumber;
  DWORD dwPlatformID;
}
  DLLVERSIONINFO;

#define DLLVER_PLATFORM_WINDOWS 0x00000001
#define DLLVER_PLATFORM_NT      0x00000002

typedef HRESULT (CALLBACK *DLLGETVERSIONPROC)(DLLVERSIONINFO *);

#endif /* not DLLVER_PLATFORM_WINDOWS */

DWORD
Sysdep::get_dll_version (const char *name)
{
  wchar_t wname[PATH_MAX];
  MultiByteToWideChar (932, 0, name, -1, wname, PATH_MAX);
  HINSTANCE hinst = GetModuleHandleW (wname);
  if (!hinst)
    return 0;

  DLLGETVERSIONPROC DllGetVersion =
    DLLGETVERSIONPROC (GetProcAddress (hinst, "DllGetVersion"));

  if (!DllGetVersion)
    return 0;

  DLLVERSIONINFO dvi = {sizeof dvi};
  if (SUCCEEDED (DllGetVersion (&dvi)))
    return PACK_VERSION (dvi.dwMajorVersion, dvi.dwMinorVersion);

  return 0;
}
