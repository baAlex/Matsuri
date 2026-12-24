/*

Copyright (c) 2026 Alexander Brandt

The contents of this file are subject to the terms of the
Common Development and Distribution License (the "License").
You may not use this file except in compliance with the License.

If a copy of the CDDL was not distributed with this file, You
can obtain one at https://opensource.org/license/CDDL-1.0.
*/

#include "ui.hpp"
#include <assert.h>


namespace yui = yuika;


// Cookies are easier to check than ids (strings are nasty)

static constexpr uint32_t COOKIE_VOL = 0b000'001;
static constexpr uint32_t COOKIE_PAN = 0b000'010;
static constexpr uint32_t COOKIE_TUN = 0b000'011;
static constexpr uint32_t COOKIE_LEN = 0b000'100;
static constexpr uint32_t COOKIE_MUTE = 0b000'101;
static constexpr uint32_t COOKIE_SOLO = 0b000'110;
static constexpr uint32_t COOKIE_MORE = 0b000'111;

static constexpr uint32_t COOKIE_BD = 0b001'000;
static constexpr uint32_t COOKIE_SD = 0b010'000;
static constexpr uint32_t COOKIE_HC = 0b011'000;
static constexpr uint32_t COOKIE_HO = 0b100'000;
static constexpr uint32_t COOKIE_CY = 0b101'000;
static constexpr uint32_t COOKIE_TH = 0b110'000;
static constexpr uint32_t COOKIE_TL = 0b111'000;


class Knob : public yui::Button
{
  public:
	Knob(const std::string& label, const std::string& measure)
	{
		auto& box = SetNewChild<yui::VBox>();
		box.AddNewChild<yui::Text>(measure);
		box.AddNewChild<yui::Text>(label);
	}

	yui::EventPropagation OnMouse(yui::MouseGesture gesture, yui::Vector position, uint32_t& cookie,
	                              const Widget& target) override
	{
		const auto ret = yui::Button::OnMouse(gesture, position, cookie, target);
		if (target.GetClassId() == "ButtonWithText")
			cookie = GetCookie(); // Replace with our cookie
		return ret;
	}
};

class VoiceTile : public yui::HBox
{
  public:
	VoiceTile(const char* label)
	{
		SetStretch(true, false);

		auto& vbox = AddNewChild<yui::VBox>();
		vbox.SetStretch(true, false);

		// TODO, I need a table widget

		auto& row1 = vbox.AddNewChild<yui::HBox>();
		row1.AddNewChild<yui::Text>(label).SetId("RackText");

		auto& row2 = vbox.AddNewChild<yui::HBox>();
		row2.SetStretch(true, false);
		row2.AddNewChild<yui::ButtonWithText>("M").SetCookie(COOKIE_MUTE);
		row2.AddNewChild<yui::ButtonWithText>("S").SetCookie(COOKIE_SOLO);
		row2.AddNewChild<yui::Spacer>();
		row2.AddNewChild<yui::ButtonWithText>("+").SetCookie(COOKIE_MORE);

		auto& row3 = vbox.AddNewChild<yui::HBox>();
		row3.SetStretch(true, false);
		row3.AddNewChild<Knob>("VOL", "100%").SetCookie(COOKIE_VOL).SetStretch(true, false);
		row3.AddNewChild<Knob>("PAN", "CEN").SetCookie(COOKIE_PAN).SetStretch(true, false);

		auto& row4 = vbox.AddNewChild<yui::HBox>();
		row4.SetStretch(true, false);
		row4.AddNewChild<Knob>("TUN", "0").SetCookie(COOKIE_TUN).SetStretch(true, false);
		row4.AddNewChild<Knob>("LEN", "100%").SetCookie(COOKIE_LEN).SetStretch(true, false);
	}

	yui::EventPropagation OnMouse(yui::MouseGesture, yui::Vector, uint32_t& cookie, const yui::Widget&) override
	{
		cookie |= GetCookie(); // Append our cookie
		return yui::EventPropagation::KeepPassingIt;
	}
};

class AboutTile : public yui::HBox
{
  public:
	AboutTile()
	{
		AddNewChild<yui::ButtonWithText>("Matsuri", yui::Button::Style::Flat);
	}
};

class TileFrame : public yui::Frame // Just decoration
{
  public:
	static constexpr int PADDING = 16; // Is not a good idea to bloat yuika with proper padding right now,
	                                   // let's keep it on the widget side of things

	TileFrame()
	{
		SetStretch(true, false); // Flex-like feature that sounds good on paper, but sadly,
		//  looks nauseating when resizing the window
		SetClassId("TileFrame");
	}

	yui::Vector OnLayout(yui::LayoutApi& api, Metric m, yui::Vector available_size) const override
	{
		switch (m)
		{
		case Metric::MinimumSize: return (m_content != nullptr) ? api.MinimumSize(*m_content) + PADDING : yui::Vector{};
		case Metric::SizeOn: return Frame::OnLayout(api, m, available_size);
		}
	}

	yui::Widget::ChildInLayout GetChildInLayout(yui::LayoutApi& api, size_t, yui::Vector size,
	                                            yui::Vector) const override
	{
		return {*m_content, {PADDING / 2, PADDING / 2}, api.SizeOn(*m_content, size - PADDING), {}};
	}

	void OnDraw(yui::DrawApi& api, yui::Rect available_rect) override
	{
		assert(available_rect.size.x >= api.MinimumSize(*this).x - api.Margin(*this).x);
		assert(available_rect.size.y >= api.MinimumSize(*this).y - api.Margin(*this).y);

		api.SetHitRectangle(available_rect);
		api.DrawRectangle(available_rect, yui::DrawApi::BUTTON_BACKGROUND);
		api.DrawBorder(available_rect, yui::DrawApi::BorderStyle::ThickOutset);

#if 0
		api.DrawCheckerBoardRectangle(yui::DrawApi::RED, available_rect);
#endif
	}
};


class ScrollFrame : public yui::Frame // Just changes the size behaviour and adds a border
{
  public:
	static constexpr int PADDING = 2;

	ScrollFrame()
	{
		SetClassId("ScrollFrame");
		SetStretch(true, true);
	}

	yui::Vector OnLayout(yui::LayoutApi& api, Metric m, yui::Vector available_size) const override
	{
		switch (m)
		{
		case Metric::MinimumSize: return yui::Vector{PADDING, PADDING}; // Ignore child size
		case Metric::SizeOn: return yui::Frame::OnLayout(api, m, available_size);
		}
	}

	yui::Widget::ChildInLayout GetChildInLayout(yui::LayoutApi&, size_t, yui::Vector size, yui::Vector) const override
	{
		return {*m_content, {PADDING / 2, PADDING / 2}, size - PADDING, {}}; // We don't ask child regarding size
	}

	void OnDraw(yui::DrawApi& api, yui::Rect available_rect) override
	{
		assert(available_rect.size.x >= api.MinimumSize(*this).x - api.Margin(*this).x);
		assert(available_rect.size.y >= api.MinimumSize(*this).y - api.Margin(*this).y);

		api.SetHitRectangle(available_rect);
		api.DrawBorder(available_rect, yui::DrawApi::BorderStyle::Solid, yui::DrawApi::RED);
	}
};


class ScrollBar : public yui::VBox
{
  public:
	ScrollBar()
	{
		SetClassId("ScrollBar");
		SetStretch(false, true);

		AddNewChild<yui::ButtonWithText>("<");
		auto& centre = AddNewChild<yui::Button>();
		AddNewChild<yui::ButtonWithText>(">");

		centre.SetStretch(true, true);
	}
};


class MainContainer : public yui::VBox
{
	yui::EventPropagation OnMouse(yui::MouseGesture gesture, yui::Vector, uint32_t& cookie, const yui::Widget&) override
	{
		if (cookie != 0 && gesture == yui::MouseGesture::Press)
			printf("Received cookie %b\n", cookie); // TODO, do proper decoding, check for zero is good enough for now

		return yui::EventPropagation::StopIt; // No more bubbling, thanks
	}
};

void UiFrontend::CreateUi(yui::Frame& root)
{
	auto& main_container = root.SetNewChild<MainContainer>();
	main_container.SetStretch(true, true);

#if 1
#ifndef NDEBUG
	// Just another toolbar for debugging purposes
	auto& dev_toolbar = main_container.AddNewChild<yui::HBox>(true); // Wrap to test clipping
	dev_toolbar.SetStretch(true, false);
	dev_toolbar.AddNewChild<yui::ButtonWithText>("File");
	dev_toolbar.AddNewChild<yui::ButtonWithText>("Edit");
	dev_toolbar.AddNewChild<yui::ButtonWithText>("View");
	dev_toolbar.AddNewChild<yui::ButtonWithText>("Format");
	dev_toolbar.AddNewChild<yui::ButtonWithText>("Tools");
	dev_toolbar.AddNewChild<yui::ButtonWithText>("Table");
	dev_toolbar.AddNewChild<yui::ButtonWithText>("Window");
	dev_toolbar.AddNewChild<yui::ButtonWithText>("Help");
	dev_toolbar.AddNewChild<yui::Button>().SetStretch(true, true);
	dev_toolbar.AddNewChild<yui::ButtonWithText>("?");
#endif

	auto& scrollable_hbox = main_container.AddNewChild<yui::HBox>();
	scrollable_hbox.SetStretch(true, true);

#ifndef NDEBUG
	scrollable_hbox.AddNewChild<ScrollBar>(); // To the left, for debugging purposes, it
	                                          // should expose ScrollFrame's corner cases
#endif

	auto& scroll_frame = scrollable_hbox.AddNewChild<ScrollFrame>();
	{
		auto& voices = scroll_frame.SetNewChild<yui::HBox>(true, yui::HBox::WrapStyle::Justify);
		voices.SetStretch(true, true);
		voices.SetScroll(false, true);

		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Bass Drum").SetCookie(COOKIE_BD);
		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Snare Drum").SetCookie(COOKIE_SD);

#ifndef NDEBUG
		voices.AddNewChild<yuika::ButtonWithText>(":)").SetClassId("LargeMarginTest");
#endif

		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Hat Closed").SetCookie(COOKIE_HC);
		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Hat Open").SetCookie(COOKIE_HO);
		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Cymbal").SetCookie(COOKIE_CY);
		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Tom High").SetCookie(COOKIE_TH);
		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Tom Low").SetCookie(COOKIE_TL);
		voices.AddNewChild<TileFrame>().SetNewChild<AboutTile>();
	}

	scrollable_hbox.AddNewChild<ScrollBar>(); // And again

	// I cannot think on a purpose for a status bar, so far it only
	// helps on debuging the layout
#ifndef NDEBUG
	main_container.AddNewChild<yui::ButtonWithText>("[status bar]").SetStretch(true, false);
#endif

#ifndef NDEBUG
	// #if 0
	auto& dev_toolbar2 = main_container.AddNewChild<yui::VBox>(true);
	dev_toolbar2.SetStretch(true, true);
	dev_toolbar2.AddNewChild<yui::Text>("Vertical here");
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("File");
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("Edit");
	dev_toolbar2.AddNewChild<yui::Button>().SetStretch(true, true);
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("View");
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("Format");
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("Tools");
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("Table");
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("Window");
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("Help");
	dev_toolbar2.AddNewChild<yui::ButtonWithText>("?");
#endif

#else
	main_container.AddNewChild<yui::Text>("Simple test");
	main_container.AddNewChild<yui::ButtonWithText>("Hello 1");
	main_container.AddNewChild<yui::ButtonWithText>("Hello 2");
#endif
}


void UiFrontend::Initialise(int width, int height)
{
	UiBackend::Initialise(width, height);

	CreateUi(m_yui.GetRoot());

	// Draw first frame,
	// TODO, ugly design, the backend should do this
	m_yui.Draw({width, height}, reinterpret_cast<uint32_t*>(m_buffer));
}
