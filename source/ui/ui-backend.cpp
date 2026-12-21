/*

Copyright (c) 2026 Alexander Brandt

The contents of this file are subject to the terms of the
Common Development and Distribution License (the "License").
You may not use this file except in compliance with the License.

If a copy of the CDDL was not distributed with this file, You
can obtain one at https://opensource.org/license/CDDL-1.0.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui.hpp"

extern "C"
{
#include "../version.h"
}


// Based on Nakst tutorial:
// https://nakst.gitlab.io/tutorial/clap-part-1.html
// https://nakst.gitlab.io/tutorial/clap-part-2.html
// https://nakst.gitlab.io/tutorial/clap-part-3.html
// Thanks mate!


// ############################


static thread_local int s_scary_shining_red_button = 0; // 'thread_local' is pretty much what I can do,
                                                        // other solutions depends on how DAWs handle
                                                        // plugins.


#if (MATSURI_UI == MATSURI_UI_X11)
// Error handling robbed from GLFW (if I'm going to copy, I'm going to copy from the best):
// https://github.com/glfw/glfw/blob/92dcf4ce74f2e2554a98fea09be7c705c17daa5a/src/x11_init.c#L1098

// And not just the functions, the style as well.

/*
Copyright (c) 2002-2006 Marcus Geelnard

Copyright (c) 2006-2019 Camilla Löwy

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would
   be appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not
   be misrepresented as being the original software.

3. This notice may not be removed or altered from any source
   distribution.
*/

static thread_local XErrorHandler s_X11_previous_error_handler;

static int sX11ErrorHandler(Display* display, XErrorEvent* event) noexcept
{
	// PROTIP, don't throw exceptions here, it's a callback
	s_scary_shining_red_button = 1;

	{
		char text[256];
		strcpy(text, "X11 error: ");
		XGetErrorText(display, event->error_code, text + strlen("X11 error: "),
		              static_cast<int>(sizeof(text) - strlen("X11 error: ")));

		fprintf(stderr, "X11 error: \"%s\"\n", text);
	}

	return 0;
}

void sGrabX11ErrorHandler()
{
	s_X11_previous_error_handler = XSetErrorHandler(sX11ErrorHandler);
}

void sReleaseX11ErrorHandler(Display* display)
{
	XSync(display, False); // TODO, shouldn't this be after XSetErrorHandler?
	                       // EDIT, observation shows that's fine
	XSetErrorHandler(s_X11_previous_error_handler);
	s_X11_previous_error_handler = nullptr;
}
#endif


#if (MATSURI_UI == MATSURI_UI_WIN32)
static int s_initialisations = 0;
#endif


// ############################


void UiBackend::Initialise(int width, int height)
{
	// We are a plugin, many instances can be initialised... but that
	// doesn't mean that a broken API will somehow work on a second try
	if (s_scary_shining_red_button != 0)
		throw BrokenState();

	// Allocate buffer
	m_width = width;
	m_height = height;
	m_buffer_size = static_cast<size_t>(width * height) * sizeof(uint32_t);
	if ((m_buffer = realloc(nullptr, m_buffer_size)) == nullptr)
		throw std::bad_alloc();

	memset(m_buffer, 0, m_buffer_size);
	m_cursor = {};

	// Specific API things
#if (MATSURI_UI == MATSURI_UI_X11)
	{
		// Create display,
		// GLFW checks nullity
		// https://github.com/glfw/glfw/blob/92dcf4ce74f2e2554a98fea09be7c705c17daa5a/src/x11_init.c#L1292
		if ((m_x11_display = XOpenDisplay(nullptr)) == nullptr)
			throw std::runtime_error("Cannot open default X11 display");

		// Create window,
		// GLFW uses error handler here
		// https://github.com/glfw/glfw/blob/92dcf4ce74f2e2554a98fea09be7c705c17daa5a/src/x11_window.c#L609
		sGrabX11ErrorHandler();
		{
			XSetWindowAttributes attributes = {};
			m_x11_window = XCreateWindow(m_x11_display, DefaultRootWindow(m_x11_display), 0, 0,
			                             static_cast<unsigned int>(m_width), static_cast<unsigned int>(m_height), 0, 0,
			                             InputOutput, CopyFromParent, CWOverrideRedirect, &attributes);
		}
		sReleaseX11ErrorHandler(m_x11_display);

		if (m_x11_window == None)
			throw std::runtime_error("Cannot create X11 window");

		// Embeddable property, name, and inputs to receive
		// GLFW is not checking for properties nor hints errors
		// https://github.com/glfw/glfw/blob/92dcf4ce74f2e2554a98fea09be7c705c17daa5a/src/x11_window.c#L692
		sGrabX11ErrorHandler(); // ... but differently to GLFW, we don't own a window, so we better catch
		{                       // error before the default error handler does it
			const Atom embed_info_atom = XInternAtom(m_x11_display, "_XEMBED_INFO", False);

			uint32_t embed_info_data[2] = {0 /* version */, 0 /* not mapped */};
			XChangeProperty(m_x11_display, m_x11_window, embed_info_atom, embed_info_atom, 32, PropModeReplace,
			                reinterpret_cast<uint8_t*>(embed_info_data), 2);

			XStoreName(m_x11_display, m_x11_window, MATSURI_NAME);

			XSelectInput(m_x11_display, m_x11_window,
			             SubstructureNotifyMask | ExposureMask | PointerMotionMask | ButtonPressMask |
			                 ButtonReleaseMask | KeyPressMask | KeyReleaseMask | StructureNotifyMask | EnterWindowMask |
			                 LeaveWindowMask | ButtonMotionMask | KeymapStateMask | FocusChangeMask |
			                 PropertyChangeMask);
		}
		sReleaseX11ErrorHandler(m_x11_display);

		// Create image
		sGrabX11ErrorHandler();
		{
			m_x11_image = XCreateImage(m_x11_display,                                         // display
			                           DefaultVisual(m_x11_display, 0),                       // visual
			                           static_cast<unsigned>(DefaultDepth(m_x11_display, 0)), // depth
			                           ZPixmap,                           // format (XYBitmap, XYPixmap, or ZPixmap)
			                           0,                                 // offset
			                           reinterpret_cast<char*>(m_buffer), // data
			                           static_cast<unsigned>(m_width),    //
			                           static_cast<unsigned>(m_height),   //
			                           32,                                // bitmap_pad
			                           (m_width * static_cast<int>(sizeof(uint32_t))) // bytes_per_line
			);

			// """ The XCreateImage function allocates the memory needed for an XImage structure for the specified
			// display but does not allocate space for the image itself. """
			// (https://xorg.freedesktop.org/releases/current/doc/libX11/libX11/libX11.html#XCreateImage)

			// """ The red, green, and blue mask values are defined for Z format images only and are derived from
			// the Visual structure passed in. """ (ditto)

			// """ XDestroyImage function calls frees both the image structure and the data pointed to by the image
			// structure. """ (ditto)

			// """ The red, green, and blue mask values are defined for Z format images only and are derived from
			// the Visual structure passed in. """ (ditto)
		}
		sReleaseX11ErrorHandler(m_x11_display);

		if (m_x11_image == nullptr)
			throw std::runtime_error("Cannot create X11 image");

		if (m_x11_image->bits_per_pixel != 32)
			throw std::runtime_error("Unknown X11 image format");

		// Initialise Yui
		{
			m_yui.Initialise(static_cast<uint32_t>(m_x11_image->red_mask),
			                 static_cast<uint32_t>(m_x11_image->green_mask),
			                 static_cast<uint32_t>(m_x11_image->blue_mask));
		}
	}

#elif (MATSURI_UI == MATSURI_UI_WIN32)
	{
		// MessageBoxW(nullptr, L"UiBackend::Initialise", L"Matsuri", MB_OK);

		// Register a window class
		if (s_initialisations == 0)
		{
			WNDCLASS window_class = {};

			window_class.lpfnWndProc = Win32OnEvent;
			window_class.cbWndExtra = sizeof(UiBackend*);
			window_class.lpszClassName = MATSURI_URI;
			window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
			window_class.style = CS_DBLCLKS;

			if (RegisterClass(&window_class) == 0)
				throw std::runtime_error("Cannot register window class");

			s_initialisations++;
		}

		// Create window
		m_win32_window = CreateWindow(MATSURI_URI, MATSURI_NAME, WS_CHILDWINDOW | WS_CLIPSIBLINGS, CW_USEDEFAULT, 0,
		                              m_width, m_height, GetDesktopWindow(), nullptr, nullptr, nullptr);

		if (m_win32_window == nullptr)
			throw std::runtime_error("Cannot create window");

		SetLastError(0);
		if (SetWindowLongPtr(m_win32_window, 0, reinterpret_cast<LONG_PTR>(this)) == 0)
		{
			// """ To determine success or failure, clear the last error information by calling SetLastError with 0,
			// then call SetWindowLongPtr. Function failure will be indicated by a return value of zero and a
			// GetLastError result that is nonzero. """
			// (https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowlongptra)

			if (GetLastError() != 0)
				throw std::runtime_error("SetWindowLongPtr() error");
		}

		// Initialise Yui
		m_yui.Initialise(0x00FF0000, 0x0000FF00, 0x000000FF); // BI_RGB in UiBackend::Win32OnEvent()
	}
#endif
}


void UiBackend::Deinitialise() noexcept
{
	// Free our stuff
	free(m_buffer);

	// Are we broken?, return?,
	// broken X11 is horribly dangerous, it can crash the entire DAW,
	// it's better to leak memory than make things worse
	if (s_scary_shining_red_button != 0)
		return;

	// Specific API things
#if (MATSURI_UI == MATSURI_UI_X11)
	{
		m_x11_image->data = nullptr; // XDestroyImage() also free data
		XDestroyImage(m_x11_image);

		XDestroyWindow(m_x11_display, m_x11_window);
		XCloseDisplay(m_x11_display);
	}

#elif (MATSURI_UI == MATSURI_UI_WIN32)
	{
		DestroyWindow(m_win32_window);
		if (--s_initialisations == 0)
			UnregisterClass(MATSURI_URI, nullptr);
	}
#endif
}


#if (MATSURI_UI == MATSURI_UI_X11)
void UiBackend::SetParent(Window parent_window)
{
	if (s_scary_shining_red_button != 0)
		throw BrokenState();

	// Running "QT_QPA_PLATFORM=xcb qtractor" makes XReparentWindow() succeed,
	// on the other hand "QT_QPA_PLATFORM=wayland qtractor" succeeds then crashes
	// everything.

	// And it's not Qtractor fault, but Qt, Wayland has a X11 compatibility layer so
	// it's doing fine on pretending being compatible, it's Qt doing the glue wrong.

	// Here, what it seems to be an invalid 'parent_window' is being pass:
	// https://github.com/rncbc/qtractor/blob/04b568651c70cc8e6bd135b79e47d270314c913c/src/qtractorClapPlugin.cpp#L3128

	sGrabX11ErrorHandler();
	{
		XReparentWindow(m_x11_display, m_x11_window, parent_window, 0, 0);
		XFlush(m_x11_display);
	}
	sReleaseX11ErrorHandler(m_x11_display);
}
#elif (MATSURI_UI == MATSURI_UI_WIN32)
void UiBackend::SetParent_(HWND parent_window)
{
	if (s_scary_shining_red_button != 0)
		throw BrokenState();

	if (SetParent(m_win32_window, parent_window) == nullptr)
	{
		s_scary_shining_red_button = 1;
		throw std::runtime_error("SetParent() error");
	}
}
#endif


void UiBackend::Show()
{
	if (s_scary_shining_red_button != 0)
		throw BrokenState();

#if (MATSURI_UI == MATSURI_UI_X11)
	sGrabX11ErrorHandler();
	{
		XMapRaised(m_x11_display, m_x11_window);
		XFlush(m_x11_display);
	}
	sReleaseX11ErrorHandler(m_x11_display);

#elif (MATSURI_UI == MATSURI_UI_WIN32)
	// No error to check
	// """ If the window was previously visible, the return value is nonzero. If the window was previously hidden, the
	// return value is zero. """ (https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindow)
	ShowWindow(m_win32_window, SW_SHOW);
#endif
}

void UiBackend::Hide()
{
	if (s_scary_shining_red_button != 0)
		throw BrokenState();

#if (MATSURI_UI == MATSURI_UI_X11)
	sGrabX11ErrorHandler();
	{
		XUnmapWindow(m_x11_display, m_x11_window);
		XFlush(m_x11_display);
	}
	sReleaseX11ErrorHandler(m_x11_display);

#elif (MATSURI_UI == MATSURI_UI_WIN32)
	ShowWindow(m_win32_window, SW_HIDE);
#endif
}


void UiBackend::Resize(int width, int height)
{
	if (s_scary_shining_red_button != 0)
		throw BrokenState();

	if (width == m_width && height == m_height)
		return;

	// Reallocate buffer?
	if (static_cast<size_t>(width * height) * sizeof(uint32_t) > m_buffer_size)
	{
		m_buffer_size = static_cast<size_t>(width * height) * sizeof(uint32_t);
		m_buffer_size = (m_buffer_size * 3) / 2;

		// printf("%zu, %f MB\n", m_buffer_size, static_cast<double>(m_buffer_size) / 1000.0 / 1000.0);

		void* prev = m_buffer;
		if ((m_buffer = realloc(m_buffer, m_buffer_size)) == nullptr)
		{
			m_buffer = prev;
			throw std::bad_alloc();
		}
	}

	// Update Yui
	m_width = width;
	m_height = height;
	m_yui.Draw({m_width, m_height}, reinterpret_cast<uint32_t*>(m_buffer));

	// Update specific API
#if (MATSURI_UI == MATSURI_UI_X11)
	sGrabX11ErrorHandler();
	{
		m_x11_image->width = m_width;
		m_x11_image->height = m_height;
		m_x11_image->bytes_per_line = m_width * static_cast<int>(sizeof(uint32_t));
		m_x11_image->data = reinterpret_cast<char*>(m_buffer);

		XResizeWindow(m_x11_display, m_x11_window, static_cast<unsigned int>(m_x11_image->width),
		              static_cast<unsigned int>(m_x11_image->height));
		XPutImage(m_x11_display, m_x11_window, DefaultGC(m_x11_display, 0), m_x11_image, 0, 0, 0, 0,
		          static_cast<unsigned int>(m_x11_image->width), static_cast<unsigned int>(m_x11_image->height));
	}
	sReleaseX11ErrorHandler(m_x11_display);

#elif (MATSURI_UI == MATSURI_UI_WIN32)
	// https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-movewindow
	// https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-invalidaterect

	// FALSE to avoid a partial WM_PAINT
	if (MoveWindow(m_win32_window, 0, 0, m_width, m_height, FALSE) == 0)
	{
		s_scary_shining_red_button = 1;
		throw std::runtime_error("MoveWindow() error");
	}

	// Now send a WM_PAINT for the entire window
	if (InvalidateRect(m_win32_window, nullptr, TRUE) == 0)
	{
		s_scary_shining_red_button = 1;
		throw std::runtime_error("InvalidateRect() error");
	}

	// Nakst uses this function instead of InvalidateRect()
	// https://nakst.gitlab.io/tutorial/clap-part-3.html
	// RedrawWindow(m_win32_window, nullptr, nullptr, RDW_INVALIDATE);
#endif
}


#if (MATSURI_UI == MATSURI_UI_X11)
void UiBackend::OnFdEvent()
{
	if (s_scary_shining_red_button != 0)
		throw BrokenState();

	sGrabX11ErrorHandler();
	{
		XFlush(m_x11_display);

		while (XPending(m_x11_display))
		{
			XEvent event;
			XNextEvent(m_x11_display, &event);

			if (event.type == ButtonPress)
			{
				if (event.xbutton.button == Button1)
					m_yui.MousePress({static_cast<int>(m_cursor.x), static_cast<int>(m_cursor.y)});
				else if (event.xbutton.button == Button4)
					m_yui.MouseScroll({static_cast<int>(m_cursor.x), static_cast<int>(m_cursor.y)}, {0, 1});
				else if (event.xbutton.button == Button5)
					m_yui.MouseScroll({static_cast<int>(m_cursor.x), static_cast<int>(m_cursor.y)}, {0, -1});
			}
			else if (event.type == ButtonRelease)
			{
				if (event.xbutton.button == Button1)
					m_yui.MouseRelease({static_cast<int>(m_cursor.x), static_cast<int>(m_cursor.y)});
			}
			else if (event.type == MotionNotify)
			{
				// GLFW, doesn't do gymnastics with position (seems to be the only part where X11 is sane)
				// https://github.com/glfw/glfw/blob/92dcf4ce74f2e2554a98fea09be7c705c17daa5a/src/x11_window.c#L1459
				m_cursor.x = event.xmotion.x;
				m_cursor.y = event.xmotion.y;
				m_yui.MouseMoves({static_cast<int>(m_cursor.x), static_cast<int>(m_cursor.y)});
			}

			// First update yui, it has to react to previous inputs
			const auto changed_rect = m_yui.Draw({m_width, m_height}, reinterpret_cast<uint32_t*>(m_buffer));
			if (changed_rect.size.x > 0 || changed_rect.size.y > 0)
			{
				// We put it into screen, obviously
				XPutImage(m_x11_display, m_x11_window, DefaultGC(m_x11_display, 0), m_x11_image, changed_rect.pos.x,
				          changed_rect.pos.y, changed_rect.pos.x, changed_rect.pos.y,
				          static_cast<unsigned int>(changed_rect.size.x),
				          static_cast<unsigned int>(changed_rect.size.y));
			}

			// Then, we meet our obligations with X11
			if (event.type == Expose)
			{
				if (event.xexpose.window == m_x11_window)
				{
					// And yes, we put it into screen again, is a bit wasteful from code
					// perspective, BUT, it may be worse to do an union of both rects and
					// update a bigger region just to save ourselves from some repetition
					XPutImage(m_x11_display, m_x11_window, DefaultGC(m_x11_display, 0), m_x11_image, event.xexpose.x,
					          event.xexpose.y, event.xexpose.x, event.xexpose.y,
					          static_cast<unsigned int>(event.xexpose.width),
					          static_cast<unsigned int>(event.xexpose.height));
				}
			}

			XFlush(m_x11_display);
		}
	}
	sReleaseX11ErrorHandler(m_x11_display);
}


#elif (MATSURI_UI == MATSURI_UI_WIN32)
LRESULT CALLBACK UiBackend::Win32OnEvent(HWND window, UINT message, WPARAM w_param, LPARAM l_param) noexcept
{
	// PROTIP, don't throw exceptions here, it's a callback
	auto self = reinterpret_cast<UiBackend*>(GetWindowLongPtr(window, 0));

	if (self == nullptr) // TODO, what?, is not a message for us?
		return DefWindowProc(window, message, w_param, l_param);

	if (message == WM_PAINT)
	{
		PAINTSTRUCT paint;
		BITMAPINFO info = {};

		HDC dc = BeginPaint(window, &paint);
		if (dc == nullptr)
		{
			s_scary_shining_red_button = 1;
			return 666;
		}

		info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		info.bmiHeader.biWidth = self->m_width;
		info.bmiHeader.biHeight = -self->m_height;
		info.bmiHeader.biPlanes = 1;
		info.bmiHeader.biBitCount = 32;
		info.bmiHeader.biCompression = BI_RGB;

		if (StretchDIBits(dc, 0, 0, self->m_width, self->m_height, 0, 0, self->m_width, self->m_height, self->m_buffer,
		                  &info, DIB_RGB_COLORS, SRCCOPY) == 0)
		{
			s_scary_shining_red_button = 1;
			return 666;
		}

		EndPaint(window, &paint);
	}
	else if (message == WM_SIZE) // We only get called when MoveWindow() is called
	{
		// printf("%i x %i\n", LOWORD(l_param), HIWORD(l_param));
	}
	else
	{
		return DefWindowProc(window, message, w_param, l_param);
	}

	return 0;
}
#endif
