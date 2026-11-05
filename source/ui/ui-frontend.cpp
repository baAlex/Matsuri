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
		// SetStretch(true, false);
		SetClassId("TileFrame");
	}

	void OnLayout(yui::LayoutApi& api) override
	{
		m_minimum_size = api.Margin(*this) + PADDING;
		if (m_content != nullptr)
			m_minimum_size += m_content->GetMinimumSize();
	}

	yui::Widget::ChildInLayout GetChildInLayout(yui::LayoutApi&, size_t, yui::Vector size, yui::Vector) const override
	{
		return {*m_content, {PADDING / 2, PADDING / 2}, m_content->GetSizeOn(size - PADDING), {}};
	}

	void OnDraw(yui::DrawApi& api, yui::Rect available_rect) override
	{
		assert(available_rect.size.x >= m_minimum_size.x - api.Margin(*this).x);
		assert(available_rect.size.y >= m_minimum_size.y - api.Margin(*this).y);

		api.SetHitRectangle(available_rect);
		api.DrawRectangle(available_rect, yui::DrawApi::BACKGROUND);
		api.DrawBorder(available_rect, yui::DrawApi::BorderStyle::ThickOutset);

#if 0
		api.DrawCheckerBoardRectangle(yui::DrawApi::RED, available_rect);
#endif
	}
};


class ScrollableArea : public yui::Frame
{
  public:
	static constexpr int PADDING = 16;

	ScrollableArea()
	{
		SetClassId("ScrollableArea");
		SetStretch(true, true);
	}

	void OnLayout(yui::LayoutApi& api) override
	{
		m_minimum_size = api.Margin(*this) + PADDING; // Ignoring child size on purpose
	}

	yui::Widget::ChildInLayout GetChildInLayout(yui::LayoutApi&, size_t, yui::Vector size, yui::Vector) const override
	{
		return {*m_content, {PADDING / 2, PADDING / 2}, size - PADDING, {}}; // We don't ask child regarding size
	}

	void OnDraw(yui::DrawApi& api, yui::Rect available_rect) override
	{
		assert(available_rect.size.x >= m_minimum_size.x - api.Margin(*this).x);
		assert(available_rect.size.y >= m_minimum_size.y - api.Margin(*this).y);

		api.SetHitRectangle(available_rect);

#if 1
		api.DrawBorder(available_rect, yui::DrawApi::BorderStyle::Solid, yui::DrawApi::RED);
		api.DrawCheckerBoardRectangle({available_rect.pos + PADDING / 2, available_rect.size - PADDING},
		                              yui::DrawApi::RED);
#endif
	}
};


class ScrollBar : public yui::Widget
{
  protected:
	yui::VBox m_box; // A component because I don't want to expose Box's AddChild(),
	                 // also the reason of inherit from Widget

  public:
	ScrollBar()
	{
		SetClassId("ScrollBar");
		m_box.SetStretch(false, true);

		m_box.AddNewChild<yui::ButtonWithText>("<");
		auto& centre = m_box.AddNewChild<yui::Button>();
		m_box.AddNewChild<yui::ButtonWithText>(">");

		centre.SetStretch(true, true);
	}

	// clang-format off
	size_t GetChildrenNo() const override      { return m_box.GetChildrenNo(); }
	Widget& GetChild(size_t no) const override { return m_box.GetChild(no); }

	ChildInLayout GetChildInLayout(yui::LayoutApi& api, size_t no, yui::Vector available_size,
	                               yui::Vector position) const override
	{
		return m_box.GetChildInLayout(api, no, available_size, position);
	}

	yui::Vector GetMinimumSize() const override                      { return m_box.GetMinimumSize(); }
	yui::Vector GetSizeOn(yui::Vector available_size) const override { return m_box.GetSizeOn(available_size); }

	void OnLayout(yui::LayoutApi& api) override                       { return m_box.OnLayout(api); }
	void OnDraw(yui::DrawApi& api, yui::Rect available_rect) override { return m_box.OnDraw(api, available_rect); }

	yui::EventPropagation OnMouse(yui::MouseGesture gesture, yui::Vector cursor_pos, uint32_t& cookie,
	                              const yui::Widget& target) override
	{
		return m_box.OnMouse(gesture, cursor_pos, cookie, target);
	}

	Widget& SetStretch(bool x, bool y) override { return m_box.SetStretch(x, y); }
	bool GetStretchX() const override           { return m_box.GetStretchX(); }
	bool GetStretchY() const override           { return m_box.GetStretchY(); }
	// clang-format on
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
	if (true)
	{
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
	}

	auto& scrollable_hbox = main_container.AddNewChild<yui::HBox>();
	scrollable_hbox.SetStretch(true, true);

	scrollable_hbox.AddNewChild<ScrollBar>(); // To the left, for debugging purposes, it
	                                          // should expose ScrollableArea's corner cases

	auto& scrollable_area = scrollable_hbox.AddNewChild<ScrollableArea>();
	{
		auto& voices = scrollable_area.SetNewChild<yui::HBox>(true, yui::HBox::WrapStyle::Justify);
		voices.SetStretch(true, true);

		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Bass Drum").SetCookie(COOKIE_BD);
		voices.AddNewChild<TileFrame>().SetNewChild<VoiceTile>("Snare Drum").SetCookie(COOKIE_SD);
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
	if (true)
	{
		main_container.AddNewChild<yui::ButtonWithText>("[status bar]").SetStretch(true, false);
	}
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
