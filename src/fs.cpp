#include "fs.h"
#ifndef _WIN32
#include <iostream>
void toggle_fullscreen(sf::Window& window) {
	std::cout << "I have couldn't be asked to make non Windows borderless fullscreen. Long live Bill Gates I guess..." << std::endl;
}
#endif
#include <windows.h>
// i hate the windows api
void toggle_fullscreen(sf::Window& window)
{
	static bool fullscreen = false;
	static WINDOWPLACEMENT previous = { sizeof(WINDOWPLACEMENT) };
	
	HWND hwnd = window.getNativeHandle();
	LONG_PTR style = GetWindowLongPtr(hwnd, GWL_STYLE);
	
	fullscreen = !fullscreen;

	if (fullscreen) {
		MONITORINFO mi = { sizeof(MONITORINFO) };
		GetWindowPlacement(hwnd, &previous); // remember size/position to restore later
		GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
		SetWindowLongPtr(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW); // remove title bar and borders
		SetWindowPos(hwnd, HWND_TOP,
			mi.rcMonitor.left, mi.rcMonitor.top,
			mi.rcMonitor.right - mi.rcMonitor.left,
			mi.rcMonitor.bottom - mi.rcMonitor.top,
			SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
	}
	else {
		SetWindowLongPtr(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
		SetWindowPlacement(hwnd, &previous);
		SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
	}
}
