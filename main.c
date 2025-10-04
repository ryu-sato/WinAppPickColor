#include <windows.h>
#include "resource.h"

#define ID_TIMER		0
#define ID_MOUSE		WM_USER + 100
#define IDM_MOUSEMOVE	1
#define GETPIXEL		50

struct pickcolor
{
	COLORREF color;
	struct pickcolor *from;
	struct pickcolor *next;
};

LRESULT CALLBACK WndProc        (HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK ColorInfoProc  (HWND, UINT, WPARAM, LPARAM);
BOOL SetHook(HWND, UINT);	//in mhook.dll
void ResetHook(void);		//in mhook.dll

HINSTANCE hInst;
HWND      hColorInfo;
HDC       hdcScreen;
COLORREF  crColor;

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInst,
				   LPSTR lpCmdLine, int nCmdShow)
{
	static char szAppName[] = "PickColor";
	HWND        hWnd;
	MSG         msg;
	HACCEL      hAccel;
	WNDCLASS    wc;

	hInst = hInstance;

	wc.style		 = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc	 = WndProc;
	wc.cbClsExtra	 = 0;
	wc.cbWndExtra	 = 0;
	wc.hInstance	 = hInstance;
	wc.hIcon		 = NULL;
	wc.hCursor		 = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
	wc.lpszMenuName	 = NULL;
	wc.lpszClassName = szAppName;

	if(!RegisterClass(&wc))
		return(0);

	hWnd = CreateWindow(szAppName, szAppName,
						WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_BORDER,
						0, 0, 0, 100,
						NULL, NULL,	hInstance, NULL);

	SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

	ShowWindow(hWnd, nCmdShow);
	UpdateWindow(hWnd);

	hAccel = LoadAccelerators(hInstance, "IDR_ACCELERATOR");

	while(GetMessage(&msg, NULL, 0, 0))
	{
		if(hColorInfo == 0 || !IsDialogMessage(hColorInfo, &msg))
		{
			if(!TranslateAccelerator(hWnd, hAccel, &msg))
			{
				TranslateMessage(&msg);
				DispatchMessage(&msg);
			}
		}
	}

	return (msg.wParam);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	static struct pickcolor *top;
	struct pickcolor        *ppc, *next;
	static HWND             hViewBmpWnd;
	static int              cxClient, cyClient;
	PAINTSTRUCT             ps;
	HDC                     hdc;
	POINT                   pt, mpt;
	HMENU                   hMenu;
	HBRUSH                  hBrush;
	RECT                    rcClient;
	int                     x, y;

	switch(msg)
	{
	case WM_CREATE:
		hColorInfo = CreateDialog(hInst, "IDD_PICKCOLOR", hWnd, ColorInfoProc);

		GetClientRect(hWnd, &rcClient);
		cxClient = rcClient.right;
		cyClient = rcClient.bottom;

		SetHook(hWnd, ID_MOUSE);
		SetTimer(hWnd, ID_TIMER, 500, NULL);

	case WM_DISPLAYCHANGE:
		if(hdcScreen)
			ReleaseDC(hWnd, hdcScreen);
		hdcScreen = CreateDC("DISPLAY", NULL, NULL, NULL);

	case ID_MOUSE:
	case WM_TIMER:
		GetCursorPos(&pt);
		crColor = GetPixel(hdcScreen, pt.x, pt.y);

		SendMessage(hColorInfo, WM_COMMAND, IDM_MOUSEMOVE, 0);
		return(0);

	case WM_RBUTTONUP:
		mpt.x = LOWORD(lParam);
		mpt.y = HIWORD(lParam);
		ClientToScreen(hWnd, &mpt);

		hMenu = GetSubMenu(LoadMenu(hInst, "PICKCOLOR"), 0);
		TrackPopupMenu(hMenu, TPM_LEFTALIGN, mpt.x, mpt.y, 0, hWnd, NULL);
		DestroyMenu(hMenu);
		return(0);

	case WM_PAINT:
		hdc = BeginPaint(hWnd, &ps);

		ppc = top;
		for(y = 0; ppc != NULL && y < cyClient - 12; y += 12)
		for(x = 0; ppc != NULL && x < cxClient - 12; x += 12)
		{
			hBrush = CreateSolidBrush(ppc->color);
			hBrush = (HBRUSH)SelectObject(hdc, hBrush);

			Rectangle(hdc, x, y, x + 13, y + 13);

			DeleteObject(SelectObject(hdc, hBrush));

			ppc = ppc->next;
		}

		EndPaint(hWnd, &ps);
		return(0);

	case WM_CLOSE:
		ppc = top;
		while(ppc != NULL)
		{
			next = ppc->next;
			free(ppc);
			ppc = next;
		}
		ResetHook();
		DestroyWindow(hWnd);
		return(0);

	case WM_DESTROY:
		DeleteDC(hdcScreen);
		KillTimer(hWnd, ID_TIMER);
		PostQuitMessage(0);
		return(0);

	case WM_COMMAND:
		switch(LOWORD(wParam))
		{
		case IDM_PICKCOLOR:
			ppc = malloc(sizeof(struct pickcolor));
			ppc->color = crColor;
			ppc->next = top;
			if(top)
				top->from = ppc;
			top = ppc;
			InvalidateRect(hWnd, NULL, TRUE);
			return(0);

/*		case IDM_VIEW_CLRWND:
			ShowWindow(hClrInfoWnd, IsWindowVisible(hClrInfoWnd) ? SW_HIDE : SW_SHOW);
			return(0);

		case IDM_VIEW_BMPWND:
			ShowWindow(hViewBmpWnd, IsWindowVisible(hViewBmpWnd) ? SW_HIDE : SW_SHOW);
			return(0);
*/		}
		return(0);
	}

	return(DefWindowProc(hWnd, msg, wParam, lParam));
}

LRESULT CALLBACK ColorInfoProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
	static HBRUSH hBrushBG;
	HBITMAP       hBitmapMask;
	POINT         pt;
	HDC           hdc, hdcMemMask;
	char          szText[256];

	switch(msg)
	{
	case WM_CTLCOLORSTATIC:
		if((HWND)lParam == GetDlgItem(hDlg, IDC_COLOR))
		{
			if(hBrushBG)
				DeleteObject(hBrushBG);
			return((LONG)(hBrushBG = CreateSolidBrush(crColor)));
		}

	case WM_CTLCOLORDLG:
		return((LONG)SelectObject((HDC)wParam, GetStockObject(WHITE_BRUSH)));

	case WM_CLOSE:
		DeleteObject(hBrushBG);
		DestroyWindow(hDlg);
		return(TRUE);

	case WM_COMMAND:
		switch(LOWORD(wParam))
		{
		case IDM_MOUSEMOVE:
			wsprintf(szText, "%d", GetRValue(crColor));
			SetWindowText(GetDlgItem(hDlg, IDC_RED), szText);
			wsprintf(szText, "%d", GetGValue(crColor));
			SetWindowText(GetDlgItem(hDlg, IDC_GREEN), szText);
			wsprintf(szText, "%d", GetBValue(crColor));
			SetWindowText(GetDlgItem(hDlg, IDC_BLUE), szText);
			wsprintf(szText, "%02X%02X%02X", GetRValue(crColor),
											 GetGValue(crColor),
											 GetBValue(crColor));
			SetWindowText(GetDlgItem(hDlg, IDC_HEXADECIMAL), szText);


			GetCursorPos(&pt);

			hdc = GetDC(GetDlgItem(hDlg, IDC_LENS));

				// ピックカーソルビットマップ表示

			hBitmapMask = LoadBitmap(hInst, "IDB_MASK");
			hdcMemMask  = CreateCompatibleDC(NULL);
			SelectObject(hdcMemMask, hBitmapMask);

			BitBlt(hdc, 0, 0, GETPIXEL, GETPIXEL, hdcMemMask, 0, 0, SRCCOPY);

			DeleteDC(hdcMemMask);
			DeleteObject(hBitmapMask);

				// スクリーン表示

			StretchBlt(hdc, 0, 0, GETPIXEL, GETPIXEL,
					   hdcScreen, pt.x - (GETPIXEL - 1) / 2, pt.y - (GETPIXEL - 1) / 2,
					   GETPIXEL, GETPIXEL,
					   SRCAND);

			ReleaseDC(GetDlgItem(hDlg, IDC_LENS), hdc);

			InvalidateRect(GetDlgItem(hDlg, IDC_COLOR), NULL, FALSE);
			return(TRUE);
		}
		return(TRUE);
	}
	return(FALSE);
}

