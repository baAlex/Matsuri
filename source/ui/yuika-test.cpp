/*

Copyright (c) 2026 Alexander Brandt

The contents of this file are subject to the terms of the
Common Development and Distribution License (the "License").
You may not use this file except in compliance with the License.

If a copy of the CDDL was not distributed with this file, You
can obtain one at https://opensource.org/license/CDDL-1.0.
*/

#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <stdlib.h>

#include "ui.hpp"
namespace yui = yuika;


static constexpr int CHANGED_RECTS_NO = 8;
struct ChangedRects
{
	SDL_FRect rect;
	float life;
	uint8_t r;
	uint8_t g;
	uint8_t b;
};

struct App
{
	SDL_Window* window;
	SDL_Renderer* renderer;
	SDL_Texture* texture;

	bool needs_redraw;

	yui::Screen screen;
	yui::Vector window_size;

	ChangedRects changed_rects[CHANGED_RECTS_NO];
	int changed_rects_cursor;
};


static int sUpdateTexture(App* app)
{
	if (app->texture != nullptr)
		SDL_DestroyTexture(app->texture);

	if ((app->texture = SDL_CreateTexture(app->renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING,
	                                      app->window_size.x, app->window_size.y)) == nullptr)
	{
		printf("SDL_CreateTexture(), %s\n", SDL_GetError());
		return 1;
	}

	return 0;
}


SDL_AppResult SDL_AppInit(void** app_raw, int, char**)
{
	App* app;

	if ((*app_raw = malloc(sizeof(App))) == nullptr)
	{
		printf("No enough memory\n");
		goto return_failure;
	}

	app = reinterpret_cast<App*>(*app_raw);
	memset(app, 0, sizeof(App));

	if (SDL_InitSubSystem(SDL_INIT_VIDEO) != true)
	{
		printf("SDL_InitSubSystem(), %s\n", SDL_GetError());
		goto return_failure;
	}

#ifndef NDEBUG
	app->window_size.x = 640;
	app->window_size.y = 480;
#else
	app->window_size.x = 480;
	app->window_size.y = 480;
#endif

	if (SDL_CreateWindowAndRenderer("Test test test", app->window_size.x, app->window_size.y, SDL_WINDOW_RESIZABLE,
	                                &app->window, &app->renderer) == false)
	{
		printf("SDL_CreateWindowAndRenderer(), %s\n", SDL_GetError());
		goto return_failure;
	}

	SDL_SetRenderVSync(app->renderer, 1);

	if (sUpdateTexture(app) != 0)
		goto return_failure;

#if 0 // Fake lower bpp
	app->screen.Initialise(0b0011111 << 16, 0b0011111 << 8, 0b0011111 << 0);
#else
	app->screen.Initialise(0x00FF0000, 0x0000FF00, 0x000000FF);
#endif

	UiFrontend::CreateUi(app->screen.GetRoot());

	memset(app->changed_rects, 0, sizeof(ChangedRects) * static_cast<size_t>(CHANGED_RECTS_NO));
	app->changed_rects_cursor = 0;

	SDL_SetRenderDrawBlendMode(app->renderer, SDL_BLENDMODE_BLEND);

	// Bye!
	return SDL_APP_CONTINUE;
return_failure:
	return SDL_APP_FAILURE;
}


SDL_AppResult SDL_AppEvent(void* app_raw, SDL_Event* event)
{
	App* app = reinterpret_cast<App*>(app_raw);

	if (event->type == SDL_EVENT_QUIT)
	{
		return SDL_APP_SUCCESS;
	}
	else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
	{
		app->screen.MousePress({static_cast<int>(event->button.x), static_cast<int>(event->button.y)});
	}
	else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP)
	{
		app->screen.MouseRelease({static_cast<int>(event->button.x), static_cast<int>(event->button.y)});
	}
	else if (event->type == SDL_EVENT_MOUSE_MOTION)
	{
		app->screen.MouseMoves({static_cast<int>(event->motion.x), static_cast<int>(event->motion.y)});
	}
	else if (event->type == SDL_EVENT_MOUSE_WHEEL)
	{
		app->screen.MouseScroll({static_cast<int>(event->wheel.mouse_x), static_cast<int>(event->wheel.mouse_y)},
		                        {static_cast<int>(event->wheel.x), static_cast<int>(event->wheel.y)});
	}
	else if (event->type == SDL_EVENT_WINDOW_RESIZED)
	{
		app->window_size.x = event->window.data1;
		app->window_size.y = event->window.data2;
		sUpdateTexture(app);
	}

	return SDL_APP_CONTINUE;
}


SDL_AppResult SDL_AppIterate(void* app_raw)
{
	App* app = reinterpret_cast<App*>(app_raw);

	void* pixels = nullptr;
	int stride = 0;
	if (SDL_LockTexture(app->texture, nullptr, &pixels, &stride) == true)
	{
		const yui::Rect changed_rect = app->screen.Draw(app->window_size, reinterpret_cast<uint32_t*>(pixels));
		if (changed_rect.size.x > 0 || changed_rect.size.y > 0)
		{
			ChangedRects* a = app->changed_rects + app->changed_rects_cursor;
			app->changed_rects_cursor = (app->changed_rects_cursor + 1) % CHANGED_RECTS_NO;
			a->rect.x = static_cast<float>(changed_rect.pos.x);
			a->rect.y = static_cast<float>(changed_rect.pos.y);
			a->rect.w = static_cast<float>(changed_rect.size.x);
			a->rect.h = static_cast<float>(changed_rect.size.y);
			a->life = 0.75f;
			a->r = static_cast<uint8_t>(SDL_rand(256 - 32) + 32);
			a->g = static_cast<uint8_t>(SDL_rand(256 - 32) + 32);
			a->b = static_cast<uint8_t>(SDL_rand(256 - 32) + 32);
		}
		SDL_UnlockTexture(app->texture);
	}
	else
	{
		printf("SDL_LockTexture(), %s\n", SDL_GetError());
		return SDL_APP_FAILURE;
	}

	SDL_SetRenderDrawColor(app->renderer, 255, 255, 255, 255);
	SDL_RenderTexture(app->renderer, app->texture, nullptr, nullptr);

	if (false)
	{
		for (ChangedRects* a = app->changed_rects; a < app->changed_rects + CHANGED_RECTS_NO; a += 1)
		{
			SDL_SetRenderDrawColor(app->renderer, a->r, a->g, a->b, static_cast<uint8_t>(a->life * 255.0f));
			SDL_RenderFillRect(app->renderer, &a->rect);
			a->life *= 1.0f - 1.0f / 25.0f; // Frame rate dependent
		}
	}

	SDL_RenderPresent(app->renderer);

	return SDL_APP_CONTINUE;
}


void SDL_AppQuit(void* app_raw, SDL_AppResult)
{
	if (app_raw == nullptr)
		return;

	App* app = reinterpret_cast<App*>(app_raw);

	if (app->texture)
		SDL_DestroyTexture(app->texture);
	if (app->renderer)
		SDL_DestroyRenderer(app->renderer);
	if (app->window)
		SDL_DestroyWindow(app->window);

	app->screen.Deinitialise();

	free(app);
}


#ifndef NDEBUG
extern "C" const char* __lsan_default_suppressions(void)
{
	// It seems to be client-side decorations on Wayland:
	return "leak:libgtk\nleak:libglib\nleak:libpango\nleak:libdecor\n";
}
#endif
