/*

Copyright (c) 2026 Alexander Brandt

The contents of this file are subject to the terms of the
Common Development and Distribution License (the "License").
You may not use this file except in compliance with the License.

If a copy of the CDDL was not distributed with this file, You
can obtain one at https://opensource.org/license/CDDL-1.0.
*/

#ifndef YUIKA_HPP
#define YUIKA_HPP

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#include <memory>
#include <string>
#include <vector>

namespace yuika
{

struct Vector
{
	int x, y;

	// clang-format off
	Vector& operator+=(const Vector& other) { this->x += other.x; this->y += other.y; return *this; }
	Vector& operator-=(const Vector& other) { this->x -= other.x; this->y -= other.y; return *this; }
	Vector& operator*=(const Vector& other) { this->x *= other.x; this->y *= other.y; return *this; }
	Vector& operator/=(const Vector& other) { this->x /= other.x; this->y /= other.y; return *this; }

	Vector& operator+=(int other) { this->x += other; this->y += other; return *this; }
	Vector& operator-=(int other) { this->x -= other; this->y -= other; return *this; }
	Vector& operator*=(int other) { this->x *= other; this->y *= other; return *this; }
	Vector& operator/=(int other) { this->x /= other; this->y /= other; return *this; }

	Vector operator+(const Vector& other) const { return {this->x + other.x, this->y + other.y}; }
	Vector operator-(const Vector& other) const { return {this->x - other.x, this->y - other.y}; }
	Vector operator*(const Vector& other) const { return {this->x * other.x, this->y * other.y}; }
	Vector operator/(const Vector& other) const { return {this->x / other.x, this->y / other.y}; }

	Vector operator+(int other) const           { return {this->x + other, this->y + other}; }
	Vector operator-(int other) const           { return {this->x - other, this->y - other}; }
	Vector operator*(int other) const           { return {this->x * other, this->y * other}; }
	Vector operator/(int other) const           { return {this->x / other, this->y / other}; }
	// clang-format on
};

struct Rect
{
	Vector pos;
	Vector size;

	bool IsPointInside(Vector position) const
	{
		if (position.x >= this->pos.x && position.y >= this->pos.y && //
		    position.x < this->pos.x + this->size.x && position.y < this->pos.y + this->size.y)
			return true;
		return false;
	}

	Rect Union(Rect other) const
	{
		const int x1 = std::min(this->pos.x, other.pos.x);
		const int y1 = std::min(this->pos.y, other.pos.y);
		const int x2 = std::max(this->pos.x + this->size.x, other.pos.x + other.size.x);
		const int y2 = std::max(this->pos.y + this->size.y, other.pos.y + other.size.y);
		return {{x1, y1}, {x2 - x1, y2 - y1}};
	}

	Rect Intersection(Rect other) const
	{
		const int x1 = std::max(this->pos.x, other.pos.x);
		const int y1 = std::max(this->pos.y, other.pos.y);
		const int x2 = std::min(this->pos.x + this->size.x, other.pos.x + other.size.x);
		const int y2 = std::min(this->pos.y + this->size.y, other.pos.y + other.size.y);
		return {{x1, y1}, {std::max(0, x2 - x1), std::max(0, y2 - y1)}};
	}

	static Rect Inverse()
	{
		Rect ret;
		ret.pos.x = INT_MAX;
		ret.pos.y = INT_MAX;
		ret.size.x = INT_MIN;
		ret.size.y = INT_MIN;
		return ret;
	}
};

class Widget;

enum class EventPropagation : uint8_t
{
	KeepPassingIt,
	TakePlaceAsAttendant,
	StopIt,
};

struct Event
{
	enum class Type : uint8_t
	{
		Scroll, // Not necessarily made by mouse scroll

		MousePress,   // Primary button, triggers if cursor is on top of widget
		MouseRelease, // Primary button, triggers only if widget was previously
		              // pressed, it does it regardless of where cursor is

		MouseClick, // Similar to release, except it checks if cursor is over widget

		MouseEnters, // Enters the widget
		MouseLeaves, // Guess it
	};

	struct Scroll // Type::Scroll
	{
		Vector amount; // Amount to apply/applied

		Vector position;     // Should have been set by 'attended_by'
		Vector content_size; // Should have been set by 'attended_by'
		Vector view_size;    // Should have been set by 'attended_by'
	};

	struct Mouse // Type::MouseX
	{
		Vector cursor_position;
	};

	uint32_t cookie; // Target's cookie set by Screen and EventApi::BubbleEvent
	Type type;

	union
	{
		Scroll scroll;
		Mouse mouse;
	};
};

class LayoutApi
{
  public:
	virtual Vector TextSize(const char* text) = 0; // Vertical is x-size only, forget about ascenders and descenders
	virtual Vector Margin(const Widget&) = 0;
	virtual Vector MinimumSize(const Widget&) = 0;
	virtual Vector SizeOn(const Widget&, Vector available_size) = 0;
};

class EventApi : public virtual LayoutApi
{
  public:
	virtual void BubbleEvent(Event&) = 0;
	virtual void BubbleAttendedEvent(Event&, Widget* attended_by) = 0;
};

class DrawApi : public virtual EventApi
{
  public:
	using Colour = uint32_t;

	static constexpr Colour BLACK = 0xFF000000;
	static constexpr Colour WHITE = 0xFFFFFFFF;
	static constexpr Colour RED = 0xFFFF0000;
	static constexpr Colour GREEN = 0xFF00FF00;
	static constexpr Colour BLUE = 0xFF0000FF;
	static constexpr Colour PINK = 0xFFFF00FF;

	static constexpr Colour BEVEL_MID = 0xFF808080;
	static constexpr Colour BEVEL_SHADOW = 0xFF404040;
	static constexpr Colour BEVEL_LIGHT = WHITE;
	static constexpr Colour BUTTON_BACKGROUND = 0xFFD4D0C8; // Windows 2000
	static constexpr Colour SCROLL_AREA_BACKGROUND = BEVEL_MID;
	static constexpr Colour SCROLL_BAR_BACKGROUND = 0xEBE9E5;

	virtual void SetHitRectangle(Rect rect) = 0;
	virtual void DrawRectangle(Rect rect, Colour colour) = 0;
	virtual void DrawCheckerBoardRectangle(Rect rect, Colour colour) = 0;

	enum class BorderStyle : uint8_t
	{
		Inset,
		Outset,
		ThickOutset,
		Solid, // Uses 'colour' argument
	};

	virtual void DrawBorder(Rect rect, BorderStyle style, Colour colour = BLACK) = 0;
	virtual void DrawText(Vector pos, Colour colour, const char* text) = 0;
};


// #### TODO, I'm in the middle of moving the draw functions to they own file
#ifndef CHARACTER_METRIC_STRUCT
#define CHARACTER_METRIC_STRUCT
struct CharacterMetric
{
	int width;
	int height;
	size_t atlas_x;
	size_t atlas_y;
	float x_offset;
	float y_offset;
	float advance;
};
#endif
void NewDrawRectangle(DrawApi::Colour colour, Rect rect, Rect clip, Vector out_size, uint32_t* output);
void NewDrawBlendRectangle(DrawApi::Colour colour, uint8_t alpha, Rect rect, Rect clip, Vector out_size,
                           uint32_t* output);
void NewDrawBorder(Rect rect, DrawApi::BorderStyle style, DrawApi::Colour colour, Rect clip, Vector out_size,
                   uint32_t* output);
void NewDrawCharacter(DrawApi::Colour colour, float pos_x, float pos_y, const CharacterMetric* ch, size_t atlas_pitch,
                      const uint8_t* atlas_data, Rect clip, Vector out_size, uint32_t* output);
void NewColourConversion(uint32_t* in_out, Vector size, const uint32_t masks[3], int stride);
// ####


class Widget
{
  public:
	Widget();
	virtual ~Widget() noexcept = default;

	struct ChildInLayout
	{
		Widget& child;
		Vector child_offset; // Relative from parent
		Vector child_size;   // Includes child margin, parents can fill this
		                     // with smaller sizes than child minimum size
		Vector next_offset;  // Relative from parent
	};

	enum class Validation : uint8_t
	{
		Draw,
		Layout
	};

	virtual size_t GetChildrenNo() const;
	virtual Widget& GetChild(size_t no) const; // Throws if there is no child
	virtual ChildInLayout
	GetChildInLayout(LayoutApi& api, size_t no, Vector available_size,
	                 Vector position) const; // Throws if there is no child, 'position' is relative from parent

	// On- prefixed methods are called from screen, from specific points of execution,
	// widgets themselves shouldn't call these
	enum class Metric
	{
		MinimumSize,
		SizeOn
	};

	virtual Vector OnMetric(LayoutApi& api, Metric, Vector) const;
	virtual void OnDraw(DrawApi& api, Rect available_rect);
	virtual EventPropagation OnEventBubbling(EventApi& api, Event&, const Widget& target, const Widget* attended_by);

	virtual Widget& SetStretch(bool x, bool y);
	virtual bool GetStretchX() const;
	virtual bool GetStretchY() const;

	Widget& SetId(const std::string& text);
	const std::string& GetId() const;
	Widget& SetClassId(const std::string& id); // A la CSS
	const std::string& GetClassId() const;
	Widget& SetCookie(uint32_t cookie);
	uint32_t GetCookie() const;
	Widget& SetValidation(Validation, bool value);
	bool GetValidation(Validation) const;

	// TODO
	Vector _m_super_secret_minimum_size; // Don't touch it >:(

  protected:
	bool m_stretch_x : 1; // Widgets can touch these ones
	bool m_stretch_y : 1;

  private:
	bool m_draw_valid : 1;
	bool m_layout_valid : 1;
	std::string m_id;
	std::string m_class_id;
	uint32_t m_cookie;
};


class Spacer : public Widget
{
  public:
	Spacer(bool stretch_x = true, bool stretch_y = true);
};


class Frame : public Widget // Widget with one children
{
  public:
	size_t GetChildrenNo() const override; // Returns zero or one
	Widget& SetChild(std::unique_ptr<Widget> widget);

	template <typename T, typename... ARGS> T& SetNewChild(ARGS&&... args)
	{
		auto widget = std::make_unique<T>(std::forward<ARGS>(args)...);
		auto& ret = *widget; // Manoeuvre to return T
		SetChild(std::unique_ptr<Widget>(std::move(widget)));
		return ret;
	}

	Widget& GetChild(size_t no) const override;
	ChildInLayout GetChildInLayout(LayoutApi& api, size_t no, Vector available_size, Vector position) const override;
	Vector OnMetric(LayoutApi& api, Metric, Vector) const override;

  protected:
	std::unique_ptr<Widget> m_content;
};


class Container : public Widget // Widget with many children
{
  public:
	virtual Widget& AddChild(std::unique_ptr<Widget> widget) = 0;

  protected:
	Container() = default;
};


class BoxFriend;
class Box : public Container
{
  public:
	enum class Direction : uint8_t
	{
		Horizontal,
		Vertical
	};

	enum class WrapStyle : uint8_t
	{
		Normal,
		Justify
	};

	Box(Direction direction, bool wrap = false, WrapStyle wrap_style = WrapStyle::Normal);

	void SetScrollable(bool x, bool y);
	bool GetScrollableX() const;
	bool GetScrollableY() const;

	size_t GetChildrenNo() const override;
	Widget& AddChild(std::unique_ptr<Widget> widget) override;

	template <typename T, typename... ARGS> T& AddNewChild(ARGS&&... args)
	{
		auto widget = std::make_unique<T>(std::forward<ARGS>(args)...);
		auto& ret = *widget;
		AddChild(std::unique_ptr<Widget>(std::move(widget)));
		return ret;
	}

	Widget& GetChild(size_t no) const override;
	ChildInLayout GetChildInLayout(LayoutApi& api, size_t no, Vector available_size, Vector position) const override;
	Vector OnMetric(LayoutApi& api, Metric, Vector) const override;
	void OnDraw(DrawApi& api, Rect available_rect) override;
	EventPropagation OnEventBubbling(EventApi&, Event&, const Widget&, const Widget*) override;

  protected:
	friend BoxFriend; // :)

	struct ChildEntry
	{
		std::unique_ptr<Widget> widget;
		size_t row;
		size_t row_position;

		int stretch;           // This one is tricky, it's only defined
		                       // on entries with 'position == 0'
		int stretch_remainder; // This one as well!
		int vertical_size;     // Same
		int vertical_offset;   // Same
	};

	Direction m_direction;
	std::vector<ChildEntry> m_children;

	bool m_wrap : 1;
	bool m_scrollable_x : 1;
	bool m_scrollable_y : 1;

	WrapStyle m_wrap_style;

	Rect m_available_rect;
	Vector m_content_size;
	Vector m_scroll_position; // Use ScrollBy() to change it

  private:
	void ResizeLayout(DrawApi& api);
	bool ScrollBy(Vector);
};


class HBox : public Box
{
  public:
	HBox(bool wrap = false, WrapStyle wrap_style = WrapStyle::Normal);
};

class VBox : public Box
{
  public:
	VBox(bool wrap = false, WrapStyle wrap_style = WrapStyle::Normal);
};


class Text : public Widget
{
  public:
	Text(std::string text);
	void OnDraw(DrawApi& api, Rect available_rect) override;
	Vector OnMetric(LayoutApi& api, Metric, Vector) const override;

  private:
	std::string m_text;
};


class Button : public Frame
{
  public:
	enum class Style : uint8_t
	{
		Normal,
		Flat // Without bevel except if cursor is on top
	};

	enum class State : uint8_t
	{
		Normal,
		Over,
		Pressed
	};

	Button(Style style = Style::Normal, EventPropagation default_propagation = EventPropagation::TakePlaceAsAttendant);
	Widget::ChildInLayout GetChildInLayout(LayoutApi& api, size_t, Vector available_size,
	                                       Vector position) const override;
	void OnDraw(DrawApi& api, Rect available_rect) override;
	EventPropagation OnEventBubbling(EventApi&, Event&, const Widget&, const Widget*) override;

  protected:
	Style m_style;
	State m_state;
	bool m_pressed : 1;
	bool m_inside : 1;
	EventPropagation m_default_propagation;
};


class ButtonWithText : public Button
{
  public:
	ButtonWithText(const std::string& text, Style style = Style::Normal,
	               EventPropagation default_propagation = EventPropagation::TakePlaceAsAttendant);
};


class ScrollBar : public Box
{
  public:
	ScrollBar(Direction direction = Box::Direction::Vertical);
	void SetScroll(Event::Scroll);
};


class ScreenFriend;
class Screen
{
  public:
	void Initialise(uint32_t r_mask, uint32_t g_mask, uint32_t b_mask);
	void Deinitialise() noexcept;
	Rect Draw(Vector size, uint32_t* out);

	void MousePress(Vector cursor_pos);
	void MouseRelease(Vector cursor_pos);
	void MouseMoves(Vector cursor_pos);
	void MouseScroll(Vector cursor_pos, Vector amount);

	Frame& GetRoot();

  private:
	friend ScreenFriend; // :)

	Vector m_size;
	Rect m_clip;

	uint32_t* m_out;
	uint32_t m_dummy;

	uint32_t m_masks[3];

	class Root final : public Frame
	{
	  public:
		Root() = default;
	};

	Root* m_root; // A pointer, so it can survive a memset and being in a C struct

	static constexpr size_t STACK_LEN = 512; // TODO, hardcoded

	struct MiniTreeEntry
	{
		// CreateMiniTree()
		Widget* widget;
		MiniTreeEntry* parent;
		MiniTreeEntry* last_child;
		int depth;

		// DrawWidget()
		Rect available_draw_rect;
		Rect clip_rect;
		Rect hit_rect;

		//
		bool pressed_as_target : 1;
		bool pressed_indirectly : 1;
		bool cursor_inside : 1;
	};

	MiniTreeEntry m_mini_tree[STACK_LEN]; // It has to be the same as stack
	size_t m_mini_tree_len;

	struct StackEntry
	{
		// CreateMiniTree(), DrawWidget()
		Widget* widget;
		MiniTreeEntry* mini;
		MiniTreeEntry* parent_mini;
		int depth;

		// DrawWidget()
		Rect available_draw_rect;
		Rect clip_rect;
	};

	StackEntry m_stack[STACK_LEN];

	uint8_t* m_font;

	bool m_draw_valid;
	bool m_layout_valid;

	void CreateMiniTree();
	void BubbleEvent(const Event&, MiniTreeEntry* target, Widget* attended_by = nullptr);
};

} // namespace yuika
#endif
