#ifndef MAIN_WIN32_H__
#define MAIN_WIN32_H__

/*
#define _CRTDBG_MAP_ALLOC
#include <stdlib.h>
#include <crtdbg.h>
*/

#include "client/renderer/gles.h"
#ifndef MCPE_DESKTOP_GL
#include <EGL/egl.h>
#endif
#define WIN32_LEAN_AND_MEAN 1
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
extern volatile int g_middleClick;
#include <windowsx.h>

#include <WinSock2.h>
#include <process.h>

#include <cstdio>
#include <cstring>
#include <vector>
#include "platform/input/Mouse.h"
#include "platform/input/Multitouch.h"
#include "util/Mth.h"
#include "AppPlatform_win32.h"
#include "client/gamespace/Gamespace.h"
#include "client/Stats.h"
#include "client/Achievements.h"

static App* g_app = 0;
static volatile bool g_running = true;

// ---------------------------------------------------------------------------
// Cursor capture ("mouse look")
//
// While playing (no menu open) the game asks us to capture the cursor: it is
// hidden, locked inside the window and re-centered after every movement, and
// the movement is reported as relative deltas. While a menu is open the cursor
// is released and visible again. See MouseHandler::grab() / release().
// ---------------------------------------------------------------------------
static HWND g_hwnd = NULL;
static bool g_wantCursorCapture = false; // the game wants mouse look right now
static bool g_cursorCaptured    = false; // capture is currently applied to the OS cursor
static bool g_windowActive      = true;  // window has the focus

// ---------------------------------------------------------------------------
// Window title/icon, fullscreen (F11), quit and small helpers used by the game
// ---------------------------------------------------------------------------
static void clipCursorToWindow(HWND hWnd);
static void centerCursor(HWND hWnd);
static bool g_fullscreen = false;
static WINDOWPLACEMENT g_savedPlacement;
static LONG g_savedStyle = 0;

bool platformIsFullscreen() { return g_fullscreen; }

void platformRequestQuit() {
	if (g_hwnd) PostMessage(g_hwnd, WM_CLOSE, 0, 0);
	else g_running = false;
}

void platformMakeDir(const char* path) { CreateDirectoryA(path, NULL); }

static void platformToggleFullscreen() {
	if (!g_hwnd) return;
	if (!g_fullscreen) {
		MONITORINFO mi;
		mi.cbSize = sizeof(mi);
		g_savedPlacement.length = sizeof(g_savedPlacement);
		GetWindowPlacement(g_hwnd, &g_savedPlacement);
		g_savedStyle = GetWindowLong(g_hwnd, GWL_STYLE);
		if (GetMonitorInfo(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST), &mi)) {
			SetWindowLong(g_hwnd, GWL_STYLE, (g_savedStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
			SetWindowPos(g_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
				mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
				SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
			g_fullscreen = true;
		}
	} else {
		SetWindowLong(g_hwnd, GWL_STYLE, g_savedStyle);
		SetWindowPlacement(g_hwnd, &g_savedPlacement);
		SetWindowPos(g_hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
		g_fullscreen = false;
	}
	if (g_cursorCaptured) { clipCursorToWindow(g_hwnd); centerCursor(g_hwnd); }
}

// Loads data/icon/<name> and scales it to size x size (box filter). Returns NULL if missing.
static HICON loadIconFromPng(const char* name, int size) {
	AppPlatform_win32 plat;
	TextureData td = plat.loadTexture(win32AssetRoot() + "icon/" + name, false);
	if (!td.data || td.w <= 0 || td.h <= 0) return NULL;
	std::vector<unsigned int> px((size_t)size * size);
	for (int y = 0; y < size; ++y) {
		for (int x = 0; x < size; ++x) {
			int sx0 = x * td.w / size, sx1 = (x + 1) * td.w / size; if (sx1 <= sx0) sx1 = sx0 + 1;
			int sy0 = y * td.h / size, sy1 = (y + 1) * td.h / size; if (sy1 <= sy0) sy1 = sy0 + 1;
			unsigned int r = 0, g = 0, b = 0, a = 0, n = 0;
			for (int sy = sy0; sy < sy1 && sy < td.h; ++sy)
				for (int sx = sx0; sx < sx1 && sx < td.w; ++sx) {
					const unsigned char* p = &td.data[(sy * td.w + sx) * 4];
					r += p[0] * p[3]; g += p[1] * p[3]; b += p[2] * p[3]; a += p[3]; ++n;
				}
			unsigned int A = n? a / n : 0;
			unsigned int R = a? r / a : 0, G = a? g / a : 0, B = a? b / a : 0;
			px[(size_t)y * size + x] = (A << 24) | (R << 16) | (G << 8) | B;
		}
	}
	std::vector<unsigned char> mask((size_t)size * size / 8 + size, 0);
	ICONINFO ii;
	ii.fIcon = TRUE; ii.xHotspot = 0; ii.yHotspot = 0;
	ii.hbmColor = CreateBitmap(size, size, 1, 32, &px[0]);
	ii.hbmMask = CreateBitmap(size, size, 1, 1, &mask[0]);
	HICON icon = CreateIconIndirect(&ii);
	DeleteObject(ii.hbmColor);
	DeleteObject(ii.hbmMask);
	return icon;
}

// Builds a 32x32 "grass block" icon at runtime (no resource file needed)
static HICON createGameIcon() {
	const int N = 32;
	unsigned int pixels[N * N]; // BGRA
	unsigned int seed = 12345;
	for (int y = 0; y < N; ++y) {
		for (int x = 0; x < N; ++x) {
			seed = seed * 1103515245u + 12345u;
			int n = (int)((seed >> 16) & 15) - 8;
			int r, g, b;
			if (x < 1 || y < 1 || x >= N - 1 || y >= N - 1) { r = 40; g = 30; b = 20; }
			else if (y < 10 || (y < 14 && ((x * 7 + y * 13) % 5 < 2))) { r = 70 + n; g = 150 + n * 2; b = 50 + n; }
			else { r = 130 + n * 2; g = 90 + n; b = 55 + n; }
			if (r < 0) r = 0; if (g < 0) g = 0; if (b < 0) b = 0;
			pixels[y * N + x] = 0xff000000u | (r << 16) | (g << 8) | b;
		}
	}
	unsigned char mask[N * N / 8];
	memset(mask, 0, sizeof(mask));
	ICONINFO ii;
	ii.fIcon = TRUE; ii.xHotspot = 0; ii.yHotspot = 0;
	ii.hbmColor = CreateBitmap(N, N, 1, 32, pixels);
	ii.hbmMask = CreateBitmap(N, N, 1, 1, mask);
	HICON icon = CreateIconIndirect(&ii);
	DeleteObject(ii.hbmColor);
	DeleteObject(ii.hbmMask);
	return icon;
}

static void getClientCenter(HWND hWnd, int& cx, int& cy) {
	RECT rc;
	GetClientRect(hWnd, &rc);
	cx = (rc.right - rc.left) / 2;
	cy = (rc.bottom - rc.top) / 2;
}

static void centerCursor(HWND hWnd) {
	int cx, cy;
	getClientCenter(hWnd, cx, cy);
	POINT p;
	p.x = cx;
	p.y = cy;
	ClientToScreen(hWnd, &p);
	SetCursorPos(p.x, p.y);
}

static void clipCursorToWindow(HWND hWnd) {
	RECT rc;
	GetClientRect(hWnd, &rc);
	POINT tl, br;
	tl.x = rc.left;  tl.y = rc.top;
	br.x = rc.right; br.y = rc.bottom;
	ClientToScreen(hWnd, &tl);
	ClientToScreen(hWnd, &br);
	RECT clip;
	clip.left = tl.x;  clip.top = tl.y;
	clip.right = br.x; clip.bottom = br.y;
	ClipCursor(&clip);
}

static void applyCursorCapture() {
	const bool shouldCapture = g_wantCursorCapture && g_windowActive && g_hwnd != NULL;
	if (shouldCapture == g_cursorCaptured)
		return;

	g_cursorCaptured = shouldCapture;
	if (shouldCapture) {
		clipCursorToWindow(g_hwnd);
		while (ShowCursor(FALSE) >= 0) {}	// make sure the cursor is hidden
		centerCursor(g_hwnd);
	} else {
		ClipCursor(NULL);
		while (ShowCursor(TRUE) < 0) {}		// make sure the cursor is visible
	}
}

/** Called from MouseHandler (game code) when the mouse is grabbed / released */
void platformSetCursorCaptured(bool captured) {
	g_wantCursorCapture = captured;
	applyCursorCapture();
}

bool platformIsCursorCaptured() {
	return g_cursorCaptured;
}

/** Position to report for a mouse message. While captured the real cursor is
    parked in the middle of the window, so that is where "the pointer" is. */
static void getReportedMousePos(HWND hWnd, LPARAM lParam, int& x, int& y) {
	if (g_cursorCaptured) {
		getClientCenter(hWnd, x, y);
	} else {
		x = GET_X_LPARAM(lParam);
		y = GET_Y_LPARAM(lParam);
	}
}

static int getBits(int bits, int startBitInclusive, int endBitExclusive, int shiftTruncate) {
	int sum = 0;
	for (int i = startBitInclusive; i<endBitExclusive; ++i)
		sum += (bits & (2<<i));
	return shiftTruncate? (sum >> startBitInclusive) : sum;
}

void resizeWindow(HWND hWnd, int nWidth, int nHeight) {
   RECT rcClient, rcWindow;
   POINT ptDiff;
     GetClientRect(hWnd, &rcClient);
     GetWindowRect(hWnd, &rcWindow);
   ptDiff.x = (rcWindow.right - rcWindow.left) - rcClient.right;
   ptDiff.y = (rcWindow.bottom - rcWindow.top) - rcClient.bottom;
   MoveWindow(hWnd,rcWindow.left, rcWindow.top, nWidth + ptDiff.x, nHeight + ptDiff.y, TRUE);
}

void toggleResolutions(HWND hwnd, int direction) {
	static int n = 0;
	static int sizes[][3] = {
		{854, 480, 1},
		{800, 480, 1},
		{480, 320, 1},
		{1024, 768, 1},
		{1280, 800, 1},
		{1024, 580, 1}
	};
	static int count = sizeof(sizes) / sizeof(sizes[0]);
	n = (count + n + direction) % count;
	
	int* size = sizes[n];
	int k = size[2];
	
	resizeWindow(hwnd, k * size[0], k * size[1]);
}

LRESULT WINAPI windowProc ( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam ) {
	LRESULT retval = 1;
	
	switch (uMsg)
	{
	case WM_KEYDOWN: {
		if (wParam == VK_F11) { if (!(lParam & (1 << 30))) platformToggleFullscreen(); return 0; }
		if (wParam == 33) toggleResolutions(hWnd, -1);
		if (wParam == 34) toggleResolutions(hWnd, +1);
		
		//if (wParam == 'Q') ((Minecraft*)g_app)->leaveGame();
		Keyboard::feed((unsigned char) wParam, 1); //(unsigned char) getBits(lParam, 16, 23, 1)

		//char* lParamConv = (char*) &lParam;
		//int convertResult =  ToUnicode(wParam, lParamConv[1], )

		return 0;
	}
	case WM_KEYUP: {
		if (wParam == VK_F11) return 0;
		Keyboard::feed((unsigned char) wParam, 0); //(unsigned char) getBits(lParam, 16, 23, 1)
		return 0;
	}
	case WM_CHAR: {
		//LOGW("WM_CHAR: %d\n", wParam);
		if(wParam >= 32)
			Keyboard::feedText(wParam);
		return 0;
	}
	case WM_LBUTTONDOWN: {
		int mx, my;
		getReportedMousePos(hWnd, lParam, mx, my);
		Mouse::feed( MouseAction::ACTION_LEFT, 1, mx, my);
		Multitouch::feed(1, 1, mx, my, 0);
		break;
	}
	case WM_LBUTTONUP: {
		int mx, my;
		getReportedMousePos(hWnd, lParam, mx, my);
		Mouse::feed( MouseAction::ACTION_LEFT, 0, mx, my);
		Multitouch::feed(1, 0, mx, my, 0);
		break;
	}
	case WM_RBUTTONDOWN: {
		int mx, my;
		getReportedMousePos(hWnd, lParam, mx, my);
		Mouse::feed( MouseAction::ACTION_RIGHT, 1, mx, my);
		break;
	}
	case WM_RBUTTONUP: {
		int mx, my;
		getReportedMousePos(hWnd, lParam, mx, my);
		Mouse::feed( MouseAction::ACTION_RIGHT, 0, mx, my);
		break;
	}
	case WM_MOUSEWHEEL: {
		int notches = GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
		if (notches == 0) notches = GET_WHEEL_DELTA_WPARAM(wParam) > 0 ? 1 : -1;
		Mouse::feed( MouseAction::ACTION_WHEEL, 0, Mouse::getX(), Mouse::getY(), 0, (short)notches);
		return 0;
	}
	case WM_MBUTTONDOWN: {
		g_middleClick = 1;
		return 0;
	}
	case WM_MOUSEMOVE: {
		if (g_cursorCaptured) {
			// Mouse look: report the movement relative to the window center and
			// put the cursor back there. The "recenter" move itself is ignored.
			int cx, cy;
			getClientCenter(hWnd, cx, cy);
			const int dx = GET_X_LPARAM(lParam) - cx;
			const int dy = GET_Y_LPARAM(lParam) - cy;
			if (dx != 0 || dy != 0) {
				Mouse::feed( MouseAction::ACTION_MOVE, 0, cx, cy, dx, dy);
				centerCursor(hWnd);
			}
			return 0;
		}
		Mouse::feed( MouseAction::ACTION_MOVE, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
		Multitouch::feed(0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0);
		break;
	}
	case WM_ACTIVATE: {
		// Release the cursor when the window loses the focus (Alt+Tab etc.)
		g_windowActive = (LOWORD(wParam) != WA_INACTIVE);
		applyCursorCapture();
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
	}
	case WM_SETCURSOR: {
		if (g_cursorCaptured && LOWORD(lParam) == HTCLIENT) {
			SetCursor(NULL);
			return TRUE;
		}
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
	}
	default:
		if (uMsg == WM_NCDESTROY) g_running = false;
		else {
			if (uMsg == WM_SIZE) {
				if (g_app) g_app->setSize( GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) );
			}
			if ((uMsg == WM_SIZE || uMsg == WM_MOVE) && g_cursorCaptured) {
				clipCursorToWindow(hWnd);
				centerCursor(hWnd);
			}
		}
		retval = DefWindowProc (hWnd, uMsg, wParam, lParam);
		break;
	}
	return retval;
}

void platform(HWND *result, int width, int height) {
	WNDCLASS wc;
	RECT wRect;
	HWND hwnd;
	HINSTANCE hInstance;

	wRect.left = 0L;
	wRect.right = (long)width;
	wRect.top = 0L;
	wRect.bottom = (long)height;

	hInstance = GetModuleHandle(NULL);

	wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
	wc.lpfnWndProc = (WNDPROC)windowProc;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = hInstance;
	// data/icon/icon.png (big) and data/icon/icon_small.png (small); generated icon as fallback
	const int bigSize = GetSystemMetrics(SM_CXICON), smallSize = GetSystemMetrics(SM_CXSMICON);
	// Icon embedded in the exe (app.rc / icon.ico) first, data/icon/*.png as a fallback
	HICON gameIcon = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(1), IMAGE_ICON, bigSize, bigSize, LR_DEFAULTCOLOR);
	HICON gameIconSmall = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(1), IMAGE_ICON, smallSize, smallSize, LR_DEFAULTCOLOR);
	if (!gameIcon) gameIcon = loadIconFromPng("icon.png", bigSize);
	if (!gameIconSmall) gameIconSmall = loadIconFromPng("icon_small.png", smallSize);
	if (!gameIcon) gameIcon = loadIconFromPng("icon_small.png", bigSize);
	if (!gameIconSmall) gameIconSmall = loadIconFromPng("icon.png", smallSize);
	if (!gameIcon) gameIcon = createGameIcon();
	if (!gameIconSmall) gameIconSmall = gameIcon;
	wc.hIcon = gameIcon ? gameIcon : LoadIcon(NULL, IDI_WINLOGO);
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = NULL;
	wc.lpszMenuName = NULL;
	wc.lpszClassName = "OGLES";

	RegisterClass(&wc);

	AdjustWindowRectEx(&wRect, WS_OVERLAPPEDWINDOW, FALSE, WS_EX_APPWINDOW | WS_EX_WINDOWEDGE);

	hwnd = CreateWindowEx(WS_EX_APPWINDOW | WS_EX_WINDOWEDGE, "OGLES", "Minecraft", WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0, 0, wRect.right-wRect.left, wRect.bottom-wRect.top, NULL, NULL, hInstance, NULL);
	*result = hwnd;
	g_hwnd = hwnd;
	if (gameIcon) {
		SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)gameIcon);
		SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)gameIconSmall);
		// the console window (this is a console application) gets the icon too
		HWND con = GetConsoleWindow();
		if (con) {
			SendMessage(con, WM_SETICON, ICON_BIG, (LPARAM)gameIcon);
			SendMessage(con, WM_SETICON, ICON_SMALL, (LPARAM)gameIconSmall);
		}
	}
}

/** Thread that reads input data via UDP network datagrams
    and fills Mouse and Keyboard structures accordingly.
	@note: The bound local net address is unfortunately
	       hard coded right now (to prevent wrong Interface) */
void inputNetworkThread(void* userdata)
{
	// set up an UDP socket for listening
	WSADATA wsaData;
	if (WSAStartup(0x101, &wsaData)) {
		printf("Couldn't initialize winsock\n");
		return;
	}

	SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
	if (s == INVALID_SOCKET) {
		printf("Couldn't create socket\n");
		return;
	}
	
	sockaddr_in addr;
	addr.sin_family = AF_INET;
	addr.sin_port = htons(9991);
	addr.sin_addr.s_addr = inet_addr("192.168.0.119");

	if (bind(s, (sockaddr*)&addr, sizeof(addr))) {
		printf("Couldn't bind socket to port 9991\n");
		return;
	}
	
	sockaddr fromAddr;
	int fromAddrLen = sizeof(fromAddr);

	char buf[1500];
	int* iptrBuf = (int*)buf;

	printf("input-server listening...\n");

	while (1) {
		int read = recvfrom(s, buf, 1500, 0, &fromAddr, &fromAddrLen);
		if (read < 0)
		{
			printf("recvfrom failed with code: %d\n", WSAGetLastError());
			return;
		}
		// Keyboard
		if (read == 2) {
			Keyboard::feed((unsigned char) buf[0], (int)buf[1]);
		}
		// Mouse
		else if (read == 16) {
			Mouse::feed(iptrBuf[0], iptrBuf[1], iptrBuf[2], iptrBuf[2]);
		}
	}
}

// Installed layout: if a "data" folder lies next to the exe, run from the exe folder so that
// assets, options.txt, worlds and screenshots all live in the one install folder.
static void platformSetupWorkingDirectory() {
	char path[MAX_PATH];
	DWORD len = GetModuleFileNameA(NULL, path, MAX_PATH);
	if (len == 0 || len >= MAX_PATH) return;
	while (len > 0 && path[len - 1] != '\\' && path[len - 1] != '/') --len;
	path[len] = 0;
	std::string dir(path);
	FILE* f = fopen((dir + "data\\images\\terrain.png").c_str(), "rb");
	if (f) { fclose(f); SetCurrentDirectoryA(dir.c_str()); }
}


// ---- Optional allocation tracker: active only if a file "memtrace.txt" exists next to the exe ----
#include <intrin.h>
#include <new>
#pragma intrinsic(_ReturnAddress)
namespace memtrace {
	struct Ent { void* p; unsigned ret; unsigned size; };
	static const unsigned CAP = 1u << 22;
	static Ent* tab = NULL;
	static volatile LONG lk = 0;
	static volatile bool on = false;
	static unsigned used = 0;
	static inline void lock() { while (InterlockedCompareExchange(&lk, 1, 0)) YieldProcessor(); }
	static inline void unlock() { InterlockedExchange(&lk, 0); }
	static inline unsigned hsh(void* p) { return (((unsigned)p >> 4) * 2654435761u) & (CAP - 1); }
	static void init() {
		FILE* f = fopen("memtrace.txt", "r");
		if (!f) return;
		fclose(f);
		tab = (Ent*)VirtualAlloc(NULL, sizeof(Ent) * CAP, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		if (tab) on = true;
	}
	static void add(void* p, void* ret, size_t size) {
		if (!on || !p) return;
		lock();
		if (used < CAP / 4 * 3) {
			unsigned i = hsh(p);
			while (tab[i].p && tab[i].p != (void*)1) i = (i + 1) & (CAP - 1);
			tab[i].p = p; tab[i].ret = (unsigned)ret; tab[i].size = (unsigned)size; ++used;
		}
		unlock();
	}
	static void del(void* p) {
		if (!on || !p) return;
		lock();
		unsigned i = hsh(p);
		for (unsigned n = 0; n < CAP && tab[i].p; ++n, i = (i + 1) & (CAP - 1)) {
			if (tab[i].p == p) { tab[i].p = (void*)1; --used; break; }
		}
		unlock();
	}
	// writes the top allocation sites (live bytes) to f
	static void report(FILE* f) {
		if (!on) return;
		struct Site { unsigned ret; unsigned long long bytes; unsigned cnt; };
		static Site sites[256];
		int ns = 0;
		unsigned long long total = 0;
		lock();
		for (unsigned i = 0; i < CAP; ++i) {
			if (tab[i].p && tab[i].p != (void*)1) {
				total += tab[i].size;
				int k = 0;
				for (; k < ns; ++k) if (sites[k].ret == tab[i].ret) break;
				if (k == ns) { if (ns < 256) { sites[ns].ret = tab[i].ret; sites[ns].bytes = 0; sites[ns].cnt = 0; ++ns; } else continue; }
				sites[k].bytes += tab[i].size; sites[k].cnt++;
			}
		}
		unlock();
		unsigned base = (unsigned)GetModuleHandleA(NULL);
		fprintf(f, "  heapLive=%lluKB top:", total / 1024);
		for (int t = 0; t < 6; ++t) {
			int best = -1;
			for (int k = 0; k < ns; ++k) if (sites[k].cnt && (best < 0 || sites[k].bytes > sites[best].bytes)) best = k;
			if (best < 0) break;
			fprintf(f, " [%08X %lluKB x%u]", sites[best].ret - base, sites[best].bytes / 1024, sites[best].cnt);
			sites[best].cnt = 0;
		}
		fprintf(f, "\n");
	}
}
void* operator new(size_t n) throw(std::bad_alloc) { void* p = malloc(n ? n : 1); if (!p) throw std::bad_alloc(); memtrace::add(p, _ReturnAddress(), n); return p; }
void* operator new[](size_t n) throw(std::bad_alloc) { void* p = malloc(n ? n : 1); if (!p) throw std::bad_alloc(); memtrace::add(p, _ReturnAddress(), n); return p; }
void* operator new(size_t n, const std::nothrow_t&) throw() { void* p = malloc(n ? n : 1); memtrace::add(p, _ReturnAddress(), n); return p; }
void* operator new[](size_t n, const std::nothrow_t&) throw() { void* p = malloc(n ? n : 1); memtrace::add(p, _ReturnAddress(), n); return p; }
void operator delete(void* p) throw() { memtrace::del(p); free(p); }
void operator delete[](void* p) throw() { memtrace::del(p); free(p); }
void operator delete(void* p, const std::nothrow_t&) throw() { memtrace::del(p); free(p); }
void operator delete[](void* p, const std::nothrow_t&) throw() { memtrace::del(p); free(p); }

// ---- Diagnostics (crash.log / perf.log next to the exe) ----
#include <time.h>
static FILE* g_diagOpen(const char* name, const char* mode) { return fopen(name, mode); }
static unsigned g_workingSetMB() {
	typedef struct { DWORD cb, PageFaultCount; SIZE_T Peak, WS, a, b, c, d, Pagefile, PeakPagefile; } PMC;
	typedef BOOL (WINAPI *Fn)(HANDLE, PMC*, DWORD);
	static Fn fn = NULL; static bool tried = false;
	if (!tried) { tried = true; HMODULE k = GetModuleHandleA("kernel32.dll"); if (k) fn = (Fn)GetProcAddress(k, "K32GetProcessMemoryInfo"); if (!fn) { HMODULE p = LoadLibraryA("psapi.dll"); if (p) fn = (Fn)GetProcAddress(p, "GetProcessMemoryInfo"); } }
	PMC m; memset(&m, 0, sizeof(m)); m.cb = sizeof(m);
	if (fn && fn(GetCurrentProcess(), &m, sizeof(m))) return (unsigned)(m.Pagefile / (1024 * 1024)); // private bytes
	return 0;
}
static LONG WINAPI g_crashFilter(EXCEPTION_POINTERS* ep) {
	FILE* f = g_diagOpen("crash.log", "a");
	if (f) {
		time_t t = time(NULL);
		fprintf(f, "=== crash %s", ctime(&t));
		fprintf(f, "code=0x%08X address=%p private=%uMB\n", (unsigned)ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress, g_workingSetMB());
		HMODULE m = NULL;
		GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)ep->ExceptionRecord->ExceptionAddress, &m);
		char mn[260] = {0}; if (m) GetModuleFileNameA(m, mn, 259);
		fprintf(f, "module=%s base=%p offset=0x%X\n", mn, m, (unsigned)((char*)ep->ExceptionRecord->ExceptionAddress - (char*)m));
		void* st[32]; USHORT n = CaptureStackBackTrace(0, 32, st, NULL);
		for (USHORT i = 0; i < n; ++i) fprintf(f, "  #%u %p (+0x%X)\n", (unsigned)i, st[i], (unsigned)((char*)st[i] - (char*)GetModuleHandleA(NULL)));
		fclose(f);
	}
	// minidump (dbghelp loaded dynamically)
	HMODULE dh = LoadLibraryA("dbghelp.dll");
	if (dh) {
		typedef BOOL (WINAPI *MDW)(HANDLE, DWORD, HANDLE, int, void*, void*, void*);
		MDW w = (MDW)GetProcAddress(dh, "MiniDumpWriteDump");
		HANDLE hf = CreateFileA("crash.dmp", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		if (w && hf != INVALID_HANDLE_VALUE) {
			struct { DWORD tid; EXCEPTION_POINTERS* ep; BOOL cl; } ei = { GetCurrentThreadId(), ep, FALSE };
			w(GetCurrentProcess(), GetCurrentProcessId(), hf, 0 /*MiniDumpNormal*/, &ei, NULL, NULL);
		}
		if (hf != INVALID_HANDLE_VALUE) CloseHandle(hf);
	}
	return EXCEPTION_EXECUTE_HANDLER;
}
extern int g_diagOff;
static const char* g_phaseNames[] = { "baseline", "noTexUpload", "noEntities", "noParticles", "noTerrain", "noSky", "noHand", "noGui" };
static int g_bisectPhase = -1; // -1: disabled
static DWORD g_bisectStart = 0;
static void g_bisectTick() {
	if (g_bisectPhase == -2) return;
	if (g_bisectPhase == -1) {
		FILE* f = fopen("bisect.txt", "r");
		if (!f) { g_bisectPhase = -2; return; }
		fclose(f); g_bisectPhase = 0; g_bisectStart = GetTickCount();
	}
	DWORD now = GetTickCount();
	if (now - g_bisectStart >= 30000) { g_bisectStart = now; g_bisectPhase = (g_bisectPhase + 1) % 8; }
	g_diagOff = (g_bisectPhase == 0) ? 0 : (1 << (g_bisectPhase - 1));
	if (g_bisectPhase == 7) g_diagOff = 64;
}
static void g_perfFrame(double frameMs) {
	g_bisectTick();
	static DWORD winStart = 0; static int frames = 0; static double worst = 0;
	DWORD now = GetTickCount();
	if (!winStart) winStart = now;
	++frames; if (frameMs > worst) worst = frameMs;
	if (now - winStart >= 10000) {
		FILE* f = g_diagOpen("perf.log", "a");
		if (f) { char ds[256]; ds[0] = 0; if (g_app) ((Minecraft*)g_app)->debugStats(ds, sizeof(ds)); fprintf(f, "phase=%s t=%lus fps=%.1f worstFrame=%.0fms private=%uMB %s\n", g_bisectPhase >= 0 ? g_phaseNames[g_bisectPhase] : "-", (unsigned long)(GetTickCount() / 1000), frames * 1000.0 / (now - winStart), worst, g_workingSetMB(), ds); memtrace::report(f); fclose(f); }
		winStart = now; frames = 0; worst = 0;
	}
}

#ifdef MCPE_DESKTOP_GL
static HDC   g_hdc   = NULL;
static HGLRC g_hglrc = NULL;
extern int g_vsync;
typedef BOOL (WINAPI *PFN_wglSwapInterval)(int);
static PFN_wglSwapInterval g_swapInterval = NULL;
static int g_vsyncApplied = -1;
void mcpeSwapBuffers() {
	if (!g_hdc) return;
	if (g_swapInterval && g_vsyncApplied != g_vsync) { g_swapInterval(g_vsync ? 1 : 0); g_vsyncApplied = g_vsync; }
	SwapBuffers(g_hdc);
}
#endif

int main(void) {
	platformSetupWorkingDirectory();
	AppContext appContext;
	MSG sMessage;

#ifndef STANDALONE_SERVER

#ifndef MCPE_DESKTOP_GL
	EGLint aEGLAttributes[] = {
		EGL_RED_SIZE,		8,
		EGL_GREEN_SIZE,		8,
		EGL_BLUE_SIZE,		8,
		EGL_ALPHA_SIZE,		8,
		EGL_DEPTH_SIZE,		16,
		EGL_RENDERABLE_TYPE, EGL_OPENGL_ES_BIT,
		EGL_NONE
	};
	EGLint aEGLContextAttributes[] = {
		EGL_CONTEXT_CLIENT_VERSION, 1,
		EGL_NONE
	};

	EGLConfig m_eglConfig[1];
	EGLint nConfigs;

#endif
	HWND hwnd;
	g_running = true;

	// Platform init.
	appContext.platform = new AppPlatform_win32();
	platform(&hwnd, appContext.platform->getScreenWidth(), appContext.platform->getScreenHeight());
	ShowWindow(hwnd, SW_SHOW);
	SetForegroundWindow(hwnd);
	SetFocus(hwnd);

#ifdef MCPE_DESKTOP_GL
	// WGL init (desktop OpenGL)
	appContext.doRender = true;
	g_hdc = GetDC(hwnd);
	{
		PIXELFORMATDESCRIPTOR pfd;
		memset(&pfd, 0, sizeof(pfd));
		pfd.nSize = sizeof(pfd);
		pfd.nVersion = 1;
		pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
		pfd.iPixelType = PFD_TYPE_RGBA;
		pfd.cColorBits = 32;
		pfd.cAlphaBits = 8;
		pfd.cDepthBits = 24;
		pfd.cStencilBits = 8;
		pfd.iLayerType = PFD_MAIN_PLANE;
		int pf = ChoosePixelFormat(g_hdc, &pfd);
		if (!pf || !SetPixelFormat(g_hdc, pf, &pfd)) {
			MessageBoxA(NULL, "Cannot set an OpenGL pixel format.", "Minecraft", MB_ICONERROR);
			return 1;
		}
		g_hglrc = wglCreateContext(g_hdc);
		if (!g_hglrc || !wglMakeCurrent(g_hdc, g_hglrc)) {
			MessageBoxA(NULL, "Cannot create an OpenGL context.\nUpdate the graphics driver.", "Minecraft", MB_ICONERROR);
			return 1;
		}
		printf("OpenGL: %s / %s\n", (const char*)glGetString(GL_VENDOR), (const char*)glGetString(GL_RENDERER));
		g_swapInterval = (PFN_wglSwapInterval)wglGetProcAddress("wglSwapIntervalEXT"); // applied from the options in mcpeSwapBuffers()
	}
#else
	// EGL init.
	appContext.display = eglGetDisplay(GetDC(hwnd));
	//m_eglDisplay = eglGetDisplay((EGLNativeDisplayType) EGL_DEFAULT_DISPLAY);

	eglInitialize(appContext.display, NULL, NULL);

	eglChooseConfig(appContext.display, aEGLAttributes, m_eglConfig, 1, &nConfigs);
	printf("EGLConfig = %p\n", m_eglConfig[0]);

	appContext.surface = eglCreateWindowSurface(appContext.display, m_eglConfig[0], (NativeWindowType)hwnd, 0);
	printf("EGLSurface = %p\n", appContext.surface);

	appContext.context = eglCreateContext(appContext.display, m_eglConfig[0], EGL_NO_CONTEXT, NULL);//aEGLContextAttributes);
	printf("EGLContext = %p\n", appContext.context);
	if (!appContext.context) {
		printf("EGL error: %d\n", eglGetError());
	}

	eglMakeCurrent(appContext.display, appContext.surface, appContext.surface, appContext.context);
	
#endif
	glInit();

#endif
	App* app = new MAIN_CLASS();

	g_app = app;
	((MAIN_CLASS*)g_app)->externalStoragePath = ".";
	((MAIN_CLASS*)g_app)->externalCacheStoragePath = ".";
	g_app->init(appContext);
	Gamespace::get().init((Minecraft*)g_app);
	Stats::init((Minecraft*)g_app);
	Achievements::init((Minecraft*)g_app);
	Gamespace::get().onGameStart((Minecraft*)g_app); // auto-sync at startup (if enabled)
	g_app->setSize(appContext.platform->getScreenWidth(), appContext.platform->getScreenHeight());

	//_beginthread(inputNetworkThread, 0, 0);
	
	memtrace::init();
	SetUnhandledExceptionFilter(g_crashFilter);
	// Main event loop
	while(g_running && !app->wantToQuit())
	{
		// Do Windows stuff:
		while (PeekMessage (&sMessage, NULL, 0, 0, PM_REMOVE) > 0) {
			if(sMessage.message == WM_QUIT) {
				g_running = false;
				break;
			}
			else {
				TranslateMessage(&sMessage);
				DispatchMessage(&sMessage);
			}
		}
		{
			// frame limiter: the PowerVR GLES emulator leaks memory per frame, so don't render faster than needed
			static LARGE_INTEGER qf, last; static bool qi = false; static double target = 0;
			if (!qi) {
				qi = true; QueryPerformanceFrequency(&qf); QueryPerformanceCounter(&last); timeBeginPeriod(1);
				#ifdef MCPE_DESKTOP_GL
				int lim = 0; // vsync already paces the frames
#else
				int lim = 60;
#endif
				FILE* lf = fopen("fpslimit.txt", "r"); if (lf) { int v = 0; if (fscanf(lf, "%d", &v) == 1) lim = v; fclose(lf); }
				target = lim > 0 ? 1000.0 / lim : 0;
			}
			DWORD t0 = GetTickCount(); app->update(); g_perfFrame((double)(GetTickCount() - t0));
			if (target > 0) {
				LARGE_INTEGER now; QueryPerformanceCounter(&now);
				double ms = (now.QuadPart - last.QuadPart) * 1000.0 / qf.QuadPart;
				while (ms < target) {
					if (target - ms > 2.0) Sleep(1); else YieldProcessor();
					QueryPerformanceCounter(&now);
					ms = (now.QuadPart - last.QuadPart) * 1000.0 / qf.QuadPart;
				}
				last = now;
			} else QueryPerformanceCounter(&last);
		}
		
		//Sleep(30);
	}

	// Give the cursor back before shutting down
	g_wantCursorCapture = false;
	applyCursorCapture();

	Stats::save();
	Gamespace::get().shutdown(); // let a running sync finish
	Sleep(50);
	delete app;
	Sleep(50);
	appContext.platform->finish();
	Sleep(50);
	delete appContext.platform;
	Sleep(50);
	//printf("_crtDumpMemoryLeaks: %d\n", _CrtDumpMemoryLeaks());
	
#ifndef STANDALONE_SERVER
	// Exit.
#ifdef MCPE_DESKTOP_GL
	wglMakeCurrent(NULL, NULL);
	if (g_hglrc) wglDeleteContext(g_hglrc);
	if (g_hdc) ReleaseDC(hwnd, g_hdc);
#else
	eglMakeCurrent(appContext.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	eglDestroyContext(appContext.display, appContext.context);
	eglDestroySurface(appContext.display, appContext.surface);
	eglTerminate(appContext.display);
#endif
#endif

	return 0;
}

#endif /*MAIN_WIN32_H__*/
