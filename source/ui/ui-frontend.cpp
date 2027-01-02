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

static constexpr uint32_t COOKIE_VOL = 0b0000'001;
static constexpr uint32_t COOKIE_PAN = 0b0000'010;
static constexpr uint32_t COOKIE_TUN = 0b0000'011;
static constexpr uint32_t COOKIE_LEN = 0b0000'100;
static constexpr uint32_t COOKIE_MUTE = 0b0000'101;
static constexpr uint32_t COOKIE_SOLO = 0b0000'110;
static constexpr uint32_t COOKIE_MORE = 0b0000'111;

static constexpr uint32_t COOKIE_BD = 0b0001'000;
static constexpr uint32_t COOKIE_SD = 0b0010'000;
static constexpr uint32_t COOKIE_HC = 0b0011'000;
static constexpr uint32_t COOKIE_HO = 0b0100'000;
static constexpr uint32_t COOKIE_CY = 0b0101'000;
static constexpr uint32_t COOKIE_TH = 0b0110'000;
static constexpr uint32_t COOKIE_TL = 0b0111'000;

static constexpr uint32_t COOKIE_SCROLL_AREA = 0b1000'000;


class Knob : public yui::Button
{
  public:
	Knob(const std::string& label, const std::string& measure)
	{
		auto& box = SetNewChild<yui::VBox>();
		box.AddNewChild<yui::Text>(measure);
		box.AddNewChild<yui::Text>(label);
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

		auto& options = row2.AddNewChild<yui::VBox>();
		options.AddNewChild<yui::ButtonWithText>("M").SetCookie(COOKIE_MUTE).SetStretch(true, false);
		options.AddNewChild<yui::ButtonWithText>("S").SetCookie(COOKIE_SOLO).SetStretch(true, false);
		options.AddNewChild<yui::ButtonWithText>("+").SetCookie(COOKIE_MORE).SetStretch(true, false);

		auto& knobs = row2.AddNewChild<yui::VBox>();
		{
			knobs.SetStretch(true, false);

			auto& vol_pan = knobs.AddNewChild<yui::HBox>();
			vol_pan.SetStretch(true, false);
			vol_pan.AddNewChild<Knob>("VOL", "100%").SetCookie(COOKIE_VOL).SetStretch(true, false);
			vol_pan.AddNewChild<Knob>("PAN", "CEN").SetCookie(COOKIE_PAN).SetStretch(true, false);

			auto& tun_len = knobs.AddNewChild<yui::HBox>();
			tun_len.SetStretch(true, false);
			tun_len.AddNewChild<Knob>("TUN", "0").SetCookie(COOKIE_TUN).SetStretch(true, false);
			tun_len.AddNewChild<Knob>("LEN", "100%").SetCookie(COOKIE_LEN).SetStretch(true, false);
		}
	}

	yui::EventPropagation OnEventBubbling(yui::EventApi&, yui::Event& e, const Widget&, const Widget*) override
	{
		e.cookie |= GetCookie(); // Append our cookie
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

	yui::Vector OnMetric(yui::LayoutApi& api, Metric m, yui::Vector available_size) const override
	{
		switch (m)
		{
		case Metric::MinimumSize: return (m_content != nullptr) ? api.MinimumSize(*m_content) + PADDING : yui::Vector{};
		case Metric::SizeOn: return Frame::OnMetric(api, m, available_size);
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


/*class ScrollFrame : public yui::Frame // Just changes the size behaviour and adds a border
{
  public:
    static constexpr int PADDING = 2;

    ScrollFrame()
    {
        SetClassId("ScrollFrame");
        SetStretch(true, true);
    }

    yui::Vector OnMetric(yui::LayoutApi& api, Metric m, yui::Vector available_size) const override
    {
        switch (m)
        {
        case Metric::MinimumSize: return yui::Vector{PADDING, PADDING}; // Ignore child size
        case Metric::SizeOn: return yui::Frame::OnMetric(api, m, available_size);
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
};*/


class MainContainer : public yui::VBox
{
  public:
	yui::ScrollBar* m_scroll_a = nullptr;
	yui::ScrollBar* m_scroll_b = nullptr;

	yui::EventPropagation OnEventBubbling(yui::EventApi&, yui::Event& e, const yui::Widget&,
	                                      const Widget* attended_by) override
	{
		switch (e.type)
		{
		case yui::Event::Type::MousePress:
		case yui::Event::Type::MouseRelease:
		case yui::Event::Type::MouseEnters:
		case yui::Event::Type::MouseLeaves: return yui::EventPropagation::KeepPassingIt;
		default: break;
		}

		printf("Received %s ", (attended_by != nullptr) ? "attended" : "unattended");
		switch (e.type)
		{
		case yui::Event::Type::Scroll: printf("Scroll"); break;
		case yui::Event::Type::MouseClick: printf("MouseClick"); break;
		default: break;
		}
		printf(" event, cookie: %b\n", e.cookie);

		if (attended_by != nullptr && e.type == yui::Event::Type::Scroll && e.cookie == COOKIE_SCROLL_AREA)
		{
			printf(" - Position: %i, %i, content size: %i, %i, view size: %i, %i\n", e.scroll.position.x,
			       e.scroll.position.y, e.scroll.content_size.x, e.scroll.content_size.y, e.scroll.view_size.x,
			       e.scroll.view_size.y);

			if (m_scroll_a != nullptr)
				m_scroll_a->SetScroll(e.scroll);
			if (m_scroll_b != nullptr)
				m_scroll_b->SetScroll(e.scroll);
		}

		return yui::EventPropagation::StopIt;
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

	auto& main_area = main_container.AddNewChild<yui::HBox>();
	main_area.SetStretch(true, true);

#ifndef NDEBUG
	main_container.m_scroll_a = &main_area.AddNewChild<yui::ScrollBar>(); // To the left, for debugging purposes, it
	                                                                      // should expose ScrollFrame's corner cases
#endif

	// auto& scroll_frame = main_area.AddNewChild<ScrollFrame>();
	{
		auto& scroll_area = main_area.AddNewChild<yui::HBox>(true, yui::HBox::WrapStyle::Justify);
		scroll_area.SetStretch(true, true);
		scroll_area.SetScrollable(false, true);
		scroll_area.SetCookie(COOKIE_SCROLL_AREA);

		scroll_area.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Bass Drum").SetCookie(COOKIE_BD);
		scroll_area.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Snare Drum").SetCookie(COOKIE_SD);

#ifndef NDEBUG
		scroll_area.AddNewChild<yui::ButtonWithText>(":)").SetClassId("LargeMarginTest");
#endif

		scroll_area.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Hat Closed").SetCookie(COOKIE_HC);
		scroll_area.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Hat Open").SetCookie(COOKIE_HO);
		scroll_area.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Cymbal").SetCookie(COOKIE_CY);
		scroll_area.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Tom High").SetCookie(COOKIE_TH);
		scroll_area.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Tom Low").SetCookie(COOKIE_TL);
		scroll_area.AddNewChild<TileFrame>().SetNewChild<AboutTile>();
	}

	main_container.m_scroll_b = &main_area.AddNewChild<yui::ScrollBar>(); // And again

	// I cannot think on a purpose for a status bar, so far it only
	// helps on debuging the layout
#ifndef NDEBUG
	main_container.AddNewChild<yui::ButtonWithText>("[status bar]").SetStretch(true, false);
	main_container.AddNewChild<yui::ScrollBar>(yui::Box::Direction::Horizontal); // And again again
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
