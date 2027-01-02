/*

Copyright (c) 2026 Alexander Brandt

The contents of this file are subject to the terms of the
Common Development and Distribution License (the "License").
You may not use this file except in compliance with the License.

If a copy of the CDDL was not distributed with this file, You
can obtain one at https://opensource.org/license/CDDL-1.0.
*/

#include "yuika.hpp"

#include <algorithm>
#include <assert.h>


namespace yuika
{
#include "sans-serif.txt"
}


// clang-format off
#define EXCEPT(code, exception_object) if( code ) { throw (exception_object); }
// clang-format on


class yuika::ScreenFriend
{
  public:
	class LayoutApiImplementation : public virtual LayoutApi
	{
	  public:
		Screen* fwend;
		Screen::MiniTreeEntry* mini;

		Vector TextSize(const char* text) override
		{
			float w = 0.0f;

			for (const char* c = text; *c != 0x00; c += 1)
			{
				if (static_cast<size_t>(*c) < FIRST_CHARACTER_CODE ||
				    (static_cast<size_t>(*c) - FIRST_CHARACTER_CODE) >= CHARACTERS_NO)
					continue;

				const CharacterMetric* ch = CHARACTERS_METRICS + (static_cast<size_t>(*c) - FIRST_CHARACTER_CODE);
				w += ch->advance;
			}

			return {static_cast<int>(w), static_cast<int>(FONT_HEIGHT)};
		}

		Vector Margin(const Widget& widget) override
		{
			// TODO, use a hashmap, using GetId() as key first, then GetClassId()
			if (widget.GetClassId() == "Text")
				return {18, 18};
			if (widget.GetClassId() == "TileFrame")
				return {24, 24};
			if (widget.GetClassId() == "Button")
				return {8, 8};
			if (widget.GetClassId() == "ButtonWithText")
				return {8, 8};
			if (widget.GetClassId() == "LargeMarginTest")
				return {64, 64};

			return {};
		}

		Vector MinimumSize(const Widget& widget) override
		{
			// Different to SizeOn(), minimum size is expensive to calculate, that's why is cached
			return widget._m_super_secret_minimum_size + Margin(widget);
		}

		Vector SizeOn(const Widget& widget, Vector available_size) override
		{
			return widget.OnMetric(*this, Widget::Metric::SizeOn, available_size);
		}
	};

	class EventApiImplementation : public LayoutApiImplementation, public virtual EventApi
	{
	  public:
		void BubbleEvent(Event& e) override
		{
			fwend->BubbleEvent(e, mini);
		}
		void BubbleAttendedEvent(Event& e, Widget* attended_by) override
		{
			fwend->BubbleEvent(e, mini, attended_by);
		}
	};

	class DrawApiImplementation final : public EventApiImplementation, public virtual DrawApi
	{
	  public:
		struct Rect hit_rect;

		void SetHitRectangle(Rect rect) noexcept override
		{
			hit_rect = rect; // If already set, we overwrite last one (don't worry is validated outside)
		}

		void DrawRectangle(Rect rect, Colour colour) noexcept override
		{
			NewDrawRectangle(colour, rect, fwend->m_clip, fwend->m_size, fwend->m_out);
		}

		void DrawCheckerBoardRectangle(Rect rect, Colour colour) noexcept override
		{
			NewDrawBlendRectangle(colour, 128, rect, fwend->m_clip, fwend->m_size, fwend->m_out);
		}

		void DrawBorder(Rect rect, BorderStyle style, Colour colour) noexcept override
		{
			NewDrawBorder(rect, style, colour, fwend->m_clip, fwend->m_size, fwend->m_out);
		}

		void DrawText(Vector pos, Colour colour, const char* text) noexcept override
		{
			auto xf = static_cast<float>(pos.x);
			auto yf = static_cast<float>(pos.y);

			for (const char* c = text; *c != 0x00; c += 1)
			{
				if (static_cast<size_t>(*c) < FIRST_CHARACTER_CODE ||
				    (static_cast<size_t>(*c) - FIRST_CHARACTER_CODE) >= CHARACTERS_NO)
					continue;

				const CharacterMetric* ch = CHARACTERS_METRICS + (static_cast<size_t>(*c) - FIRST_CHARACTER_CODE);

				NewDrawCharacter(colour, xf, yf, ch, ATLAS_WIDTH, fwend->m_font, fwend->m_clip, fwend->m_size,
				                 fwend->m_out);

				xf += ch->advance;
			}
		}
	};

	static void DrawWidget(DrawApiImplementation& api, Widget* widget, Screen::MiniTreeEntry* mini, Rect available_rect,
	                       Rect clip_rect)
	{
		// Derived from Screen::CreateMiniTree(), also, both need to
		// traverse/build the mini-tree in the same way

		assert(mini->widget == widget);
		size_t stack_cursor = 1;

		// This is a bit hacky, but we need to find where children's
		// mini tree entries start
		size_t mini_tree_index =
		    static_cast<size_t>(mini->last_child - api.fwend->m_mini_tree) - mini->widget->GetChildrenNo() + 1;

		// Add root first
		{
			Screen::StackEntry* stack_entry = api.fwend->m_stack + 0;
			stack_entry->widget = widget;
			stack_entry->available_draw_rect = available_rect;
			stack_entry->clip_rect = clip_rect;
			stack_entry->mini = mini;
		}

		// Now widget as normal
		while (stack_cursor > 0)
		{
			Screen::StackEntry stack_entry = api.fwend->m_stack[--stack_cursor];

			// Draw widget
			api.hit_rect = {};
			api.fwend->m_clip = stack_entry.clip_rect;
			api.mini = stack_entry.mini;
			stack_entry.widget->OnDraw(api, stack_entry.available_draw_rect);
			stack_entry.widget->SetValidation(Widget::Validation::Draw, true);

			if (false)
				api.DrawBorder(stack_entry.available_draw_rect, DrawApi::BorderStyle::Solid, DrawApi::BLUE);

			// Update mini tree entry
			if (stack_entry.mini != nullptr)
			{
				assert(stack_entry.mini->widget == stack_entry.widget); // Did the hack work?
				stack_entry.mini->available_draw_rect = stack_entry.available_draw_rect;
				stack_entry.mini->clip_rect = stack_entry.clip_rect;
				stack_entry.mini->hit_rect = api.hit_rect.Intersection(stack_entry.mini->clip_rect);
			}

			// Iterate children
			const size_t childs_no = stack_entry.widget->GetChildrenNo();
			if (stack_cursor + childs_no >= Screen::STACK_LEN)
				throw 1; // TODO

			Rect* parent_available_draw_rect = &stack_entry.available_draw_rect; // Just for the name
			const Rect* parent_clip_rect = &stack_entry.clip_rect;               // Same
			Vector position = {};

			stack_cursor += childs_no;
			for (size_t i = 0; i < childs_no; i += 1)
			{
				const auto [child, child_offset, child_size, next_offset] =
				    stack_entry.widget->GetChildInLayout(api, i, parent_available_draw_rect->size, position);

				const Vector child_margin = api.Margin(child);
				Vector child_size_draw = child_size;
				{
					const Vector min_size = api.MinimumSize(child);
					child_size_draw.x = std::max(child_size_draw.x, min_size.x);
					child_size_draw.y = std::max(child_size_draw.y, min_size.y);
				}

				Screen::StackEntry* child_stack_entry = api.fwend->m_stack + stack_cursor - 1 - i;

				// Stack children
				child_stack_entry->widget = &child;
				child_stack_entry->mini = api.fwend->m_mini_tree + mini_tree_index;

				child_stack_entry->available_draw_rect = {
				    parent_available_draw_rect->pos + child_offset + child_margin / 2, child_size_draw - child_margin};

				child_stack_entry->clip_rect = {parent_available_draw_rect->pos + child_offset,
				                                child_size}; // Different to above line this one keeps margins
				child_stack_entry->clip_rect = child_stack_entry->clip_rect.Intersection(*parent_clip_rect);

				// Update counters
				parent_available_draw_rect->pos += next_offset;
				parent_available_draw_rect->size -= next_offset; // TODO?
				position += next_offset;

				// Next mini tree entry
				mini_tree_index++;
			}
		}
	}
};


void yuika::Screen::Initialise(uint32_t r_mask, uint32_t g_mask, uint32_t b_mask)
{
	m_size = {1, 1};
	m_out = &m_dummy;

	m_root = new Root();
	m_root->SetStretch(true, true); // A good default value
	m_root->SetId("#__root");
	m_root->SetClassId("__RootFrame");

	if ((m_font = reinterpret_cast<uint8_t*>(malloc(sizeof(uint8_t) * ATLAS_WIDTH * ATLAS_HEIGHT))) == nullptr)
		throw 1; // TODO

	m_masks[2] = r_mask;
	m_masks[1] = g_mask;
	m_masks[0] = b_mask;

	m_draw_valid = false;
	m_layout_valid = false;

	// SDF,
	// do fragment-shader work offline, as we are 2d
	for (size_t i = 0; i < ATLAS_WIDTH * ATLAS_HEIGHT; i += 1)
	{
		const auto min = static_cast<float>(127 - 8) / 255.0f;
		const auto max = static_cast<float>(127 + 8) / 255.0f;

		auto p = static_cast<float>(ATLAS_DATA[i]) / 255.0f;
		p = (std::clamp(p, min, max) - min) / (max - min);

		// https://registry.khronos.org/OpenGL-Refpages/gl4/html/smoothstep.xhtml
		p = p * p * (3.0f - 2.0f * p); // I'm not sure, Valve uses it, but they
		// didn't take gamma in consideration, also, should I compensate it here since the
		// blitter has no idea what gamma is?.

		m_font[i] = static_cast<uint8_t>(p * 255.0f);
	}
}

void yuika::Screen::Deinitialise() noexcept
{
	delete m_root;
	free(m_font);
}


static constexpr bool DRAW_LIKE_CRAZY = false;


void yuika::Screen::CreateMiniTree()
{
	// Non-recursive, it has the good feature of carry information while
	// descending the tree, like depth, drawable rect, and more; also from our
	// end we can identify on which widget we are without asking it to widgets
	// themselves

	size_t stack_cursor = 1;
	m_mini_tree_len = 1;

	// Add root first
	{
		Screen::StackEntry* stack_entry = m_stack + 0;
		stack_entry->widget = m_root;
		stack_entry->mini = m_mini_tree;
		stack_entry->parent_mini = nullptr;
		stack_entry->depth = 1;

		Screen::MiniTreeEntry* mini_entry = m_mini_tree + 0;
		mini_entry->widget = m_root;
		mini_entry->parent = nullptr;
		mini_entry->last_child = nullptr;
		mini_entry->depth = 1;
	}

	// Now widgets as normal
	while (stack_cursor > 0)
	{
		Screen::StackEntry stack_entry = m_stack[--stack_cursor];

		// Update mini tree entry,
		// fields that weren't know when mini tree entry was created
		if (stack_entry.parent_mini != nullptr)
			stack_entry.parent_mini->last_child = stack_entry.mini;

		// Iterate children
		const size_t childs_no = stack_entry.widget->GetChildrenNo();
		if (stack_cursor + childs_no >= Screen::STACK_LEN)
			throw 1; // TODO

		stack_cursor += childs_no;
		for (size_t i = 0; i < childs_no; i += 1)
		{
			Widget& child = stack_entry.widget->GetChild(i);

			Screen::StackEntry* child_stack_entry =
			    m_stack + stack_cursor - 1 - i; // TODO, clang-tidy has an issue with this

			// Stack children,
			// just for iteration in this function
			child_stack_entry->widget = &child;
			child_stack_entry->mini = m_mini_tree + m_mini_tree_len;
			child_stack_entry->parent_mini = stack_entry.mini;
			child_stack_entry->depth = stack_entry.depth + 1;

			// Store children in mini tree,
			// other parts of the code will use it
			child_stack_entry->mini->widget = &child;
			child_stack_entry->mini->parent = stack_entry.mini;
			child_stack_entry->mini->last_child = nullptr;
			child_stack_entry->mini->depth = stack_entry.depth + 1;

			// Allocate mini tree entry
			m_mini_tree_len++;
		}
	}

	// Developers, developers, developers
	if (false)
	{
		printf("\n### CreateMiniTree():\n\n");

		for (const MiniTreeEntry* m = m_mini_tree; m < m_mini_tree + m_mini_tree_len; m += 1)
		{
			printf("%p | ", reinterpret_cast<const void*>(m));
			for (int i = 0; i < m->depth; i += 1)
				printf("-");
			printf(" \"%s\" (childs: %zu, last one: %p)\n", m->widget->GetId().c_str(), m->widget->GetChildrenNo(),
			       reinterpret_cast<const void*>(m->last_child));
		}

		printf("\nWidgets: %zu\n", m_mini_tree_len);
	}
}


yuika::Rect yuika::Screen::Draw(Vector size, uint32_t* out)
{
	ScreenFriend::DrawApiImplementation draw_api = {};
	draw_api.fwend = this;
	m_clip = {};
	m_clip.size = size;

	// Is layout updated?
	if (m_layout_valid == false)
	{
		m_layout_valid = true;
		CreateMiniTree();

		// Call OnMetric(), in reverse starting from deepest childs, leafs.
		// The idea is to widgets use this opportunity to update their size,
		// and sizes depend on the size of their child, and the childs of
		// these childs. The idea of doing it in reverse is to avoid recursion.
		for (MiniTreeEntry* m = m_mini_tree + m_mini_tree_len - 1; m >= m_mini_tree; m -= 1)
		{
			if (m->widget->GetValidation(Widget::Validation::Layout) == false)
			{
				draw_api.mini = m;
				m->widget->_m_super_secret_minimum_size =
				    m->widget->OnMetric(draw_api, Widget::Metric::MinimumSize, {});
				m->widget->SetValidation(Widget::Validation::Layout, true);
			}
		}
	}

	// Do a full draw?
	if (m_size.x != size.x || m_size.y != size.y || DRAW_LIKE_CRAZY == true)
	{
		m_draw_valid = true; // Before actual drawing!, widgets can invalidate
		                     // other widgets during draw
		m_size = size;
		m_out = out;

		// Draw
		draw_api.DrawRectangle({{0, 0}, m_size}, DrawApi::WHITE);

		ScreenFriend::DrawWidget(draw_api, m_root, m_mini_tree, Rect{{}, m_size}, Rect{{}, m_size});
		NewColourConversion(out, m_size, m_masks, m_size.x);

		if (m_draw_valid == true) // If not, we fall into a partial draw
			return {{0, 0}, m_size};
	}

	// Partial draw?
	int i = 0;
	if (m_draw_valid == false)
	{
	again:
		m_draw_valid = true; // Same as above
		Rect changed_rect = Rect::Inverse();

		for (MiniTreeEntry* i = m_mini_tree; i < m_mini_tree + m_mini_tree_len; i += 1)
		{
			// TODO, like most for loops iterating the mini tree, an obvious optimisation is to
			// keep different list/arrays/mini-trees, and not use the same one for everything

			if (i->widget->GetValidation(Widget::Validation::Draw) == true)
				continue;

			ScreenFriend::DrawWidget(draw_api, i->widget, i, i->available_draw_rect, i->clip_rect);
			changed_rect = changed_rect.Union(i->clip_rect);

			NewColourConversion(out + static_cast<size_t>(i->clip_rect.pos.x + m_size.x * i->clip_rect.pos.y),
			                    i->clip_rect.size, m_masks, m_size.x);
		}

		if (m_draw_valid == false && i++ < 2)
			goto again;

		// Done!
		m_draw_valid = true; // Regardless of 'i'
		return changed_rect;
	}

	// Nothing was done
	return {};
}


void yuika::Screen::BubbleEvent(const yuika::Event& event_reference, MiniTreeEntry* target, Widget* attended_by)
{
	ScreenFriend::EventApiImplementation event_api = {};
	event_api.fwend = this;

	// We do bubbling here
	// https://developer.mozilla.org/en-US/docs/Learn_web_development/Core/Scripting/Event_bubbling

	Event event = event_reference; // Copy it :)

	Widget* target_widget = target->widget;
	event.cookie = target_widget->GetCookie();

	for (MiniTreeEntry* m = target; m != nullptr; m = m->parent)
	{
		event_api.mini = m;
		const auto propagation = m->widget->OnEventBubbling(event_api, event, *target_widget, attended_by);

		if (m->widget->GetValidation(Widget::Validation::Draw) == false)
			m_draw_valid = false;
		if (m->widget->GetValidation(Widget::Validation::Layout) == false)
			m_layout_valid = false;

		if (propagation == EventPropagation::StopIt)
			break;
		else if (propagation == EventPropagation::TakePlaceAsAttendant)
			attended_by = m->widget;
	}
}

void yuika::Screen::MousePress(Vector cursor_pos)
{
	// Find target, going down the mini tree
	MiniTreeEntry* target = nullptr;
	for (MiniTreeEntry* next = m_mini_tree; next != nullptr;)
	{
		target = next;
		target->pressed_indirectly = true;

		// Iterate children
		next = nullptr;
		MiniTreeEntry* child = target->last_child;
		for (size_t child_no = 0; child_no < target->widget->GetChildrenNo(); child_no += 1, child -= 1)
		{
			if (child->hit_rect.IsPointInside(cursor_pos) == true)
			{
				next = child;
				break;
			}
		}
	}

	// Press event
	target->pressed_as_target = true;
	{
		Event e = {};
		e.type = Event::Type::MousePress;
		e.mouse.cursor_position = cursor_pos;
		BubbleEvent(e, target);
	}
}

void yuika::Screen::MouseRelease(Vector cursor_pos)
{
	for (MiniTreeEntry* target = m_mini_tree; target < m_mini_tree + m_mini_tree_len; target += 1)
	{
		// Release event
		if (target->pressed_as_target ==
		    true) // TODO, keep a list of what was pressed, to avoid iterate the entire thing
		{
			target->pressed_as_target = false;
			{
				Event e = {};
				e.type = Event::Type::MouseRelease;
				e.mouse.cursor_position = cursor_pos;
				BubbleEvent(e, target);
			}
		}

		// Click event
		if (target->pressed_indirectly == true) // TODO, same
		{
			target->pressed_indirectly = false;
			if (target->hit_rect.IsPointInside(cursor_pos) == true)
			{
				Event e = {};
				e.type = Event::Type::MouseClick;
				e.mouse.cursor_position = cursor_pos;
				BubbleEvent(e, target);
			}
		}
	}
}

void yuika::Screen::MouseMoves(Vector cursor_pos)
{
	// Leaves event
	for (MiniTreeEntry* target = m_mini_tree; target < m_mini_tree + m_mini_tree_len; target += 1)
	{
		if (target->cursor_inside == true && target->hit_rect.IsPointInside(cursor_pos) == false)
		{
			target->cursor_inside = false;
			{
				Event e = {};
				e.type = Event::Type::MouseLeaves;
				e.mouse.cursor_position = cursor_pos;
				BubbleEvent(e, target);
			}
		}
	}

	// Iterate tree (copy paste from MousePress)
	MiniTreeEntry* target = nullptr;
	for (MiniTreeEntry* next = m_mini_tree; next != nullptr;)
	{
		target = next;

		// Enters event
		if (target->cursor_inside == false)
		{
			target->cursor_inside = true;
			{
				Event e = {};
				e.type = Event::Type::MouseEnters;
				e.mouse.cursor_position = cursor_pos;
				BubbleEvent(e, target);
			}
		}

		// Iterate children
		next = nullptr;
		MiniTreeEntry* child = target->last_child;
		for (size_t child_no = 0; child_no < target->widget->GetChildrenNo(); child_no += 1, child -= 1)
		{
			if (child->hit_rect.IsPointInside(cursor_pos) == true)
			{
				next = child;
				break;
			}
		}
	}
}

void yuika::Screen::MouseScroll(Vector cursor_pos, Vector amount)
{
	// TODO, copy-paste, copy-paste, copy-paste (merge it with MousePress)

	// Find target, going down the mini tree
	MiniTreeEntry* target = nullptr;
	for (MiniTreeEntry* next = m_mini_tree; next != nullptr;)
	{
		target = next;

		// Iterate children
		next = nullptr;
		MiniTreeEntry* child = target->last_child;
		for (size_t child_no = 0; child_no < target->widget->GetChildrenNo(); child_no += 1, child -= 1)
		{
			if (child->hit_rect.IsPointInside(cursor_pos) == true)
			{
				next = child;
				break;
			}
		}
	}

	// Scroll event
	{
		Event e = {};
		e.type = Event::Type::Scroll;
		e.scroll.amount = amount;
		BubbleEvent(e, target);
	}
}


yuika::Frame& yuika::Screen::GetRoot()
{
	return *m_root;
}


// ############################


yuika::Widget::Widget()
{
	m_stretch_x = false; // Is not possible to set bitfields on headers
	m_stretch_y = false; // (a C++ quirk)
	m_draw_valid = false;
	m_layout_valid = false;
	_m_super_secret_minimum_size = {};
	m_cookie = 0;
}

yuika::Widget& yuika::Widget::SetId(const std::string& id)
{
	m_id = id;
	return *this;
}

yuika::Widget& yuika::Widget::SetClassId(const std::string& class_id)
{
	m_class_id = class_id;
	return *this;
}

yuika::Widget& yuika::Widget::SetCookie(uint32_t cookie)
{
	m_cookie = cookie;
	return *this;
}

yuika::Widget& yuika::Widget::SetValidation(Widget::Validation v, bool value)
{
	switch (v)
	{
	case Widget::Validation::Draw: m_draw_valid = value; break;
	case Widget::Validation::Layout: m_layout_valid = value; break;
	}

	return *this;
}

bool yuika::Widget::GetValidation(Widget::Validation v) const
{
	switch (v)
	{
	case Widget::Validation::Draw: return m_draw_valid;
	case Widget::Validation::Layout: return m_layout_valid;
	}
}

const std::string& yuika::Widget::GetId() const
{
	return m_id;
}

const std::string& yuika::Widget::GetClassId() const
{
	return m_class_id;
}

uint32_t yuika::Widget::GetCookie() const
{
	return m_cookie;
}

yuika::Widget& yuika::Widget::SetStretch(bool x, bool y)
{
	m_stretch_x = x;
	m_stretch_y = y;
	return *this;
}

bool yuika::Widget::GetStretchX() const
{
	return m_stretch_x;
}

bool yuika::Widget::GetStretchY() const
{
	return m_stretch_y;
}

void yuika::Widget::OnDraw(DrawApi& api, Rect available_rect)
{
	// There are less surprises by setting a hit rect by default
	api.SetHitRectangle({available_rect.pos, api.SizeOn(*this, available_rect.size)});
}

yuika::EventPropagation yuika::Widget::OnEventBubbling(EventApi&, Event&, const Widget&, const Widget*)
{
	return EventPropagation::KeepPassingIt;
}

yuika::Vector yuika::Widget::OnMetric(LayoutApi& api, Metric m, Vector available_size) const
{
	switch (m)
	{
	case Metric::SizeOn:
	{
		Vector ret = api.MinimumSize(*this);
		ret.x = (GetStretchX() == true && available_size.x > ret.x) ? available_size.x : ret.x;
		ret.y = (GetStretchY() == true && available_size.y > ret.y) ? available_size.y : ret.y;
		return ret;
	}
	case Metric::MinimumSize: return {};
	}
}

size_t yuika::Widget::GetChildrenNo() const
{
	return 0;
}

yuika::Widget::ChildInLayout yuika::Widget::GetChildInLayout(LayoutApi&, size_t, Vector, Vector) const
{
	throw 1; // TODO
}

yuika::Widget& yuika::Widget::GetChild(size_t) const
{
	throw 1; // TODO
}


// ############################


yuika::Spacer::Spacer(bool x, bool y)
{
	SetStretch(x, y);
	SetClassId("Spacer");
}


// ############################


size_t yuika::Frame::GetChildrenNo() const
{
	return (m_content == nullptr) ? 0 : 1;
}

yuika::Widget& yuika::Frame::SetChild(std::unique_ptr<Widget> widget)
{
	m_content = std::move(widget);
	SetValidation(Widget::Validation::Layout, false);
	return *m_content;
}

yuika::Widget::ChildInLayout yuika::Frame::GetChildInLayout(LayoutApi& api, size_t, Vector available_size, Vector) const
{
	EXCEPT(m_content == nullptr, 1); // TODO
	return {*m_content, {}, api.SizeOn(*m_content, available_size), {}};
}

yuika::Widget& yuika::Frame::GetChild(size_t) const
{
	EXCEPT(m_content == nullptr, 1); // TODO
	return *m_content;
}

yuika::Vector yuika::Frame::OnMetric(LayoutApi& api, Metric m, Vector available_size) const
{
	switch (m)
	{
	case Metric::MinimumSize: return (m_content != nullptr) ? api.MinimumSize(*m_content) : Vector{};
	case Metric::SizeOn: return Widget::OnMetric(api, m, available_size);
	}
}


// ############################


yuika::Box::Box(Direction direction, bool wrap, WrapStyle wrap_style) : Container()
{
	m_direction = direction;

	m_wrap = wrap;
	m_scrollable_x = false;
	m_scrollable_y = false;
	m_wrap_style = wrap_style;

	m_available_rect = {};
	m_content_size = {};
	m_scroll_position = {};

	SetClassId("Box");
}

size_t yuika::Box::GetChildrenNo() const
{
	return m_children.size();
}

yuika::Widget& yuika::Box::AddChild(std::unique_ptr<Widget> widget)
{
	ChildEntry entry = {};
	entry.widget = std::move(widget);
	m_children.push_back(std::move(entry));

	SetValidation(Widget::Validation::Layout, false);
	return *m_children.back().widget;
}

class yuika::BoxFriend
{
  public:
	template <typename T>
	static Widget::ChildInLayout GetChildInLayout(T& fwend, LayoutApi& api, size_t no, Vector available_size,
	                                              Vector position)
	{
		EXCEPT(no >= fwend.m_children.size(), 1); // TODO
		auto& child_entry = fwend.m_children.at(no);
		auto& row_start_entry = fwend.m_children.at(no - child_entry.row_position);
		Vector next_offset;
		Vector child_size;

		const typename T::ChildEntry* next_child_entry =
		    (no + 1 < fwend.m_children.size()) ? &fwend.m_children.at(no + 1) : nullptr;

		switch (fwend.m_direction)
		{
		case Box::Direction::Horizontal:
		{
			const int m = api.Margin(*child_entry.widget).x / 2;
			const int next_m = (next_child_entry != nullptr) ? api.Margin(*next_child_entry->widget).x / 2 : 0;

			if (child_entry.widget->GetStretchX() == true)
			{
				available_size.x = api.MinimumSize(*child_entry.widget).x + row_start_entry.stretch;
				if (static_cast<int>(child_entry.row_position) < row_start_entry.stretch_remainder)
					available_size.x += 1;
			}

			if (child_entry.widget->GetStretchY() == true && fwend.m_wrap == true)
			{
				// Without this it will extend pass the point where wrap happens
				// (where other widgets, that don't stretch, will wrap)
				available_size.y = std::max(api.MinimumSize(*child_entry.widget).y, row_start_entry.vertical_size);
			}

			child_size = api.SizeOn(*child_entry.widget, available_size);
			next_offset = {child_size.x, 0};

			next_offset.x -= std::min(next_m, m); // Chop right margin

			if (fwend.m_wrap == true && no + 1 < fwend.m_children.size() &&
			    fwend.m_children.at(no + 1).row != child_entry.row)
			{
				next_offset.x -= position.x + next_offset.x;
				next_offset.y = row_start_entry.vertical_offset;
			}
		}
		break;
		case Box::Direction::Vertical:
		{
			const int m = api.Margin(*child_entry.widget).y / 2;
			const int next_m = (next_child_entry != nullptr) ? api.Margin(*next_child_entry->widget).y / 2 : 0;

			if (child_entry.widget->GetStretchY() == true)
			{
				available_size.y = api.MinimumSize(*child_entry.widget).y + row_start_entry.stretch;
				if (static_cast<int>(child_entry.row_position) < row_start_entry.stretch_remainder)
					available_size.y += 1;
			}

			if (child_entry.widget->GetStretchX() == true && fwend.m_wrap == true)
				available_size.x = std::max(api.MinimumSize(*child_entry.widget).x, row_start_entry.vertical_size);

			child_size = api.SizeOn(*child_entry.widget, available_size);
			next_offset = {0, child_size.y};

			next_offset.y -= std::min(next_m, m); // Chop bottom margin

			if (fwend.m_wrap == true && no + 1 < fwend.m_children.size() &&
			    fwend.m_children.at(no + 1).row != child_entry.row)
			{
				next_offset.x = row_start_entry.vertical_offset;
				next_offset.y -= position.y + next_offset.y;
			}
		}
		break;
		}

		return {*child_entry.widget, {-fwend.m_scroll_position.x, -fwend.m_scroll_position.y}, child_size, next_offset};
	}
};

yuika::Widget::ChildInLayout yuika::Box::GetChildInLayout(LayoutApi& api, size_t no, Vector available_size,
                                                          Vector position) const
{
	return BoxFriend::GetChildInLayout(*this, api, no, available_size, position);
}

yuika::Widget& yuika::Box::GetChild(size_t no) const
{
	EXCEPT(no >= m_children.size(), 1); // TODO
	return *m_children.at(no).widget;
}

void yuika::Box::OnDraw(DrawApi& api, Rect available_rect)
{
	assert(available_rect.size.x >= api.MinimumSize(*this).x - api.Margin(*this).x);
	assert(available_rect.size.y >= api.MinimumSize(*this).y - api.Margin(*this).y);

	api.SetHitRectangle(available_rect);
	if (m_scrollable_x == true || m_scrollable_y == true)
		api.DrawRectangle(available_rect, DrawApi::SCROLL_AREA_BACKGROUND);

	// No layout calculation to do
	if (m_available_rect.size.x == available_rect.size.x && m_available_rect.size.y == available_rect.size.y)
		return;
	m_available_rect = available_rect;

	ResizeLayout(api); // This is a good place, OnDraw() always get called before any GetChildInLayout()

	if (m_scrollable_x == true || m_scrollable_y == true)
	{
		ScrollBy({}); // Scrolling depends on latest 'available_rect', and it changed

		// Tell our parents the news
		{
			Event event = {};

			event.type = Event::Type::Scroll;
			event.scroll.position = m_scroll_position;
			event.scroll.content_size = m_content_size;
			event.scroll.view_size = m_available_rect.size;

			api.BubbleAttendedEvent(event, this);
		}
	}
}

void yuika::Box::ResizeLayout(DrawApi& api)
{
	// Note, nomenclature here is horizontal-centric even if boxes can be vertical
	ChildEntry* row_start_entry = &m_children.at(0);
	ChildEntry* previous_row_start_entry = &m_children.at(0);
	row_start_entry->stretch = 0;
	row_start_entry->stretch_remainder = 0;
	row_start_entry->vertical_size = 0;
	row_start_entry->vertical_offset = 0;

	m_content_size = {};

	int available_width;
	switch (m_direction)
	{
	case Direction::Horizontal: available_width = m_available_rect.size.x; break;
	case Direction::Vertical: available_width = m_available_rect.size.y; break;
	}

	size_t row_no = 0;
	int row_stretch_childs_no = 0;
	int row_min_width = 0;
	size_t row_position = 0;
	int row_vertical_size = 0;
	int row_vertical_offset = 0;
	int prev_m = 0;
	int m = 0;

	for (size_t i = 0; i < m_children.size(); i += 1)
	{
		auto& child_entry = m_children[i];
		int child_min_width;
		int child_min_height;
		bool child_stretches;

		switch (m_direction)
		{
		case Direction::Horizontal:
		{
			child_min_width = api.MinimumSize(*child_entry.widget).x;
			child_min_height = api.MinimumSize(*child_entry.widget).y;
			child_stretches = child_entry.widget->GetStretchX();

			const int next_m = (i < m_children.size() - 1) ? api.Margin(*m_children[i + 1].widget).x / 2 : 0;
			m = std::min(api.Margin(*child_entry.widget).x / 2, next_m);
		}
		break;
		case Direction::Vertical:
		{
			child_min_width = api.MinimumSize(*child_entry.widget).y;
			child_min_height = api.MinimumSize(*child_entry.widget).x;
			child_stretches = child_entry.widget->GetStretchY();

			const int next_m = (i < m_children.size() - 1) ? api.Margin(*m_children[i + 1].widget).y / 2 : 0;
			m = std::min(api.Margin(*child_entry.widget).y / 2, next_m);
		}
		break;
		}

		// Wrap logic
		if (row_min_width + child_min_width > available_width)
		{
			if (row_stretch_childs_no > 0)
			{
				row_start_entry->stretch =
				    std::max(0, available_width - row_min_width - prev_m) / row_stretch_childs_no;
				row_start_entry->stretch_remainder =
				    std::max(0, available_width - row_min_width - prev_m) % row_stretch_childs_no;
			}

			row_start_entry->vertical_size = row_vertical_size;
			row_start_entry->vertical_offset = row_vertical_offset;

			m_content_size.x = std::max(m_content_size.x, row_min_width);
			m_content_size.y += row_vertical_offset;

			row_no += 1;
			row_stretch_childs_no = 0;
			row_min_width = 0;
			row_position = 0;
			row_vertical_size = 0;
			row_vertical_offset = 0;

			previous_row_start_entry = row_start_entry;
			row_start_entry = &child_entry;
		}

		if (child_min_height > row_vertical_size)
		{
			row_vertical_size = child_min_height;
			row_vertical_offset = child_min_height - m; // Chop right margin / upper margin
			// TODO, that 'm' subtraction is a compromise, a real implementation should
			// check all upper margins of next row... which I'm not doing right now,
			// I'm just taking next item margin in account
		}

		// Update child entry
		child_entry.row = row_no;
		child_entry.row_position = row_position;

		// Update row
		child_min_width -= m; // Chop right margin

		row_stretch_childs_no += child_stretches;
		row_min_width += child_min_width;

		row_position += 1;
		prev_m = m;
	}

	// One final touch on last row
	if (row_stretch_childs_no > 0)
	{
		row_start_entry->stretch = std::max(0, available_width - row_min_width - prev_m) / row_stretch_childs_no;
		row_start_entry->stretch_remainder =
		    std::max(0, available_width - row_min_width - prev_m) % row_stretch_childs_no;

		row_start_entry->vertical_size = row_vertical_size;
		row_start_entry->vertical_offset = row_vertical_offset;

		m_content_size.x = std::max(m_content_size.x, row_min_width);
		m_content_size.y += row_vertical_size;

		if (m_wrap_style == WrapStyle::Justify)
		{
			// Don't stretch, it looks like "Justify Text" in text editors
			if (previous_row_start_entry == row_start_entry)
			{
				row_start_entry->stretch = 0;
				row_start_entry->stretch_remainder = 0;
			}

			// Stretch, BUT, copying the stretching of previous row, makes rows a bit more uniform
			else if (row_start_entry->stretch > previous_row_start_entry->stretch)
			{
				row_start_entry->stretch = previous_row_start_entry->stretch;
				row_start_entry->stretch_remainder = previous_row_start_entry->stretch_remainder;
			}
		}
	}

	// Even more final touches, the nomenclature is flipped
	if (m_direction == Direction::Vertical)
		std::swap(m_content_size.x, m_content_size.y);
}

yuika::Vector yuika::Box::OnMetric(LayoutApi& api, Metric m, Vector available_size) const
{
	switch (m)
	{
	case Metric::MinimumSize:
	{
		Vector ret = {};
		int m = 0;
		for (size_t i = 0; i < m_children.size(); i += 1)
		{
			auto& child_entry = m_children[i];
			const Vector child_minimum_size = api.MinimumSize(*child_entry.widget);

			switch (m_direction)
			{
			case Direction::Horizontal:
			{
				const int next_m = (i < m_children.size() - 1) ? api.Margin(*m_children[i + 1].widget).x / 2 : 0;
				m = std::min(api.Margin(*child_entry.widget).x / 2, next_m);

				ret.x += child_minimum_size.x - m; // Chop right margin
				ret.y = std::max(child_minimum_size.y, ret.y);
			}
			break;
			case Direction::Vertical:
			{
				const int next_m = (i < m_children.size() - 1) ? api.Margin(*m_children[i + 1].widget).y / 2 : 0;
				m = std::min(api.Margin(*child_entry.widget).y / 2, next_m);

				ret.x = std::max(child_minimum_size.x, ret.x);
				ret.y += child_minimum_size.y - m; // Chop upper margin
			}
			break;
			}
		}

		switch (m_direction) // TODO, too many switches
		{
		case Direction::Horizontal: ret.x += m; break;
		case Direction::Vertical: ret.y += m; break;
		}

		switch (m_direction) // TODO, too many switches
		{
		case Direction::Horizontal: ret.y = (m_scrollable_y == true) ? 0 : ret.y; break;
		case Direction::Vertical: ret.x = (m_scrollable_x == true) ? 0 : ret.x; break;
		}

		if (m_wrap == true && m_children.size() > 0) // Take size of first child only // TODO, too many switches
		{
			switch (m_direction)
			{
			case Direction::Horizontal: ret.x = api.MinimumSize(*m_children[0].widget).x; break;
			case Direction::Vertical: ret.y = api.MinimumSize(*m_children[0].widget).y; break;
			}
		}

		return ret;
	}
	case Metric::SizeOn:
	{
		return Widget::OnMetric(api, m, available_size);
	}
	}
}

yuika::HBox::HBox(bool wrap, WrapStyle wrap_style) : Box(Direction::Horizontal, wrap, wrap_style)
{
	SetClassId("HBox");
}

yuika::VBox::VBox(bool wrap, WrapStyle wrap_style) : Box(Direction::Vertical, wrap, wrap_style)
{
	SetClassId("VBox");
}


void yuika::Box::SetScrollable(bool x, bool y)
{
	m_scrollable_x = x;
	m_scrollable_y = y;
}

bool yuika::Box::GetScrollableX() const
{
	return m_scrollable_x;
}

bool yuika::Box::GetScrollableY() const
{
	return m_scrollable_y;
}

yuika::EventPropagation yuika::Box::OnEventBubbling(EventApi&, Event& e, const Widget&, const Widget* attended_by)
{
	if (attended_by != nullptr) // We just care about unattended events
		return EventPropagation::KeepPassingIt;

	switch (e.type)
	{
	case Event::Type::Scroll:
		if (m_scrollable_y == true)
		{
			const int SCROLL_SPEED = 48; // TODO, ask the OS (good luck with Linux)

			if ((e.scroll.amount.y > 0 && ScrollBy({0, -SCROLL_SPEED}) == true) || //
			    (e.scroll.amount.y < 0 && ScrollBy({0, SCROLL_SPEED}) == true))
			{
				// Tell our parents that we took care of this event
				e.scroll.position = m_scroll_position;
				e.scroll.content_size = m_content_size;
				e.scroll.view_size = m_available_rect.size;
				e.cookie = GetCookie();

				SetValidation(Widget::Validation::Draw, false);
				return EventPropagation::TakePlaceAsAttendant;
			}
		}
		break;
	default: break;
	}

	return EventPropagation::KeepPassingIt;
}

bool yuika::Box::ScrollBy(Vector amount)
{
	const Vector prev = m_scroll_position;

	m_scroll_position += amount;

	if (m_available_rect.size.y < m_content_size.y)
		m_scroll_position.y = std::min(std::max(m_scroll_position.y, 0), m_content_size.y - m_available_rect.size.y);
	else
		m_scroll_position.y = 0;
	if (m_available_rect.size.x < m_content_size.x)
		m_scroll_position.x = std::min(std::max(m_scroll_position.x, 0), m_content_size.x - m_available_rect.size.x);
	else
		m_scroll_position.x = 0;

	return (prev.x != m_scroll_position.x || prev.y != m_scroll_position.y) ? true : false;
}


// ############################


yuika::Text::Text(std::string text) : Widget()
{
	m_text = std::move(text);
	SetClassId("Text");
}

void yuika::Text::OnDraw(DrawApi& api, Rect available_rect)
{
	assert(available_rect.size.x >= api.MinimumSize(*this).x - api.Margin(*this).x);
	assert(available_rect.size.y >= api.MinimumSize(*this).y - api.Margin(*this).y);

	api.SetHitRectangle({available_rect.pos, api.TextSize(m_text.c_str())});

#if 0
	api.DrawCheckerBoardRectangle(DrawApi::RED, {available_rect.pos, api.TextSize(m_text.c_str())});

	// Be naughty and draw outside bounds:
	api.DrawCheckerBoardRectangle(DrawApi::RED, {available_rect.pos - 999 / 2, available_rect.size + 999});
#endif

	api.DrawText(available_rect.pos, DrawApi::BLACK, m_text.c_str());
}

yuika::Vector yuika::Text::OnMetric(LayoutApi& api, Metric m, Vector available_size) const
{
	switch (m)
	{
	case Metric::MinimumSize: return api.TextSize(m_text.c_str());
	case Metric::SizeOn: return Widget::OnMetric(api, m, available_size);
	}
}


// ############################


yuika::Button::Button(Style style, EventPropagation default_propagation) : Frame()
{
	m_style = style;
	m_state = State::Normal;
	m_pressed = false;
	m_inside = false;
	m_default_propagation = default_propagation;
	SetClassId("Button");
}

void yuika::Button::OnDraw(DrawApi& api, Rect available_rect)
{
	assert(available_rect.size.x >= api.MinimumSize(*this).x - api.Margin(*this).x);
	assert(available_rect.size.y >= api.MinimumSize(*this).y - api.Margin(*this).y);

	api.SetHitRectangle(available_rect);
	api.DrawRectangle(available_rect, DrawApi::BUTTON_BACKGROUND);

	switch (m_state)
	{
	case State::Normal:
		if (m_style != Style::Flat)
			api.DrawBorder(available_rect, DrawApi::BorderStyle::Outset);
		break;
	case State::Over:
#if 1 // #ifndef NDEBUG // White for debugging purposes
		api.DrawRectangle(available_rect, DrawApi::WHITE);
#endif
		api.DrawBorder(available_rect, DrawApi::BorderStyle::Outset);
		break;
	case State::Pressed:
		api.DrawBorder(available_rect, DrawApi::BorderStyle::Solid, DrawApi::BLACK);
		api.DrawBorder({available_rect.pos + 1, available_rect.size - 2}, DrawApi::BorderStyle::Inset);
		break;
	}
}

yuika::EventPropagation yuika::Button::OnEventBubbling(EventApi&, Event& e, const Widget& target,
                                                       const Widget* attended_by)
{
	if (attended_by != nullptr) // We just care about unattended events
		return EventPropagation::KeepPassingIt;

	const State prev_state = m_state;

	switch (e.type)
	{
	case yuika::Event::Type::MousePress: m_pressed = true; break;
	case yuika::Event::Type::MouseRelease: m_pressed = false; break;

	case yuika::Event::Type::MouseEnters:
		if (&target == this)
			m_inside = true;
		break;
	case yuika::Event::Type::MouseLeaves:
		if (&target == this)
			m_inside = false;
		break;
	case yuika::Event::Type::Scroll: return EventPropagation::KeepPassingIt;
	default: break;
	}

	if (m_inside == true)
	{
#if 1 // #ifndef NDEBUG // Classic Windows don't highlight on mouse over
		m_state = (m_pressed == true) ? State::Pressed : State::Over;
#else
		if (m_style != Style::Flat)
			m_state = (m_pressed == true) ? State::Pressed : State::Normal;
		else // Classic does on flat buttons tho
			m_state = (m_pressed == true) ? State::Pressed : State::Over;
#endif
	}
	else
		m_state = State::Normal;

	if (prev_state != m_state)
		SetValidation(Widget::Validation::Draw, false);

	if (m_default_propagation == EventPropagation::TakePlaceAsAttendant)
		e.cookie = GetCookie();

	return m_default_propagation;
}

yuika::Widget::ChildInLayout yuika::Button::GetChildInLayout(LayoutApi& api, size_t, Vector available_size,
                                                             Vector) const
{
	EXCEPT(m_content == nullptr, 1); // TODO

	if (m_state == State::Pressed)
		return {*m_content, {1, 1}, api.SizeOn(*m_content, available_size - 2), {}};

	return {*m_content, {}, api.SizeOn(*m_content, available_size), {}};
}


yuika::ButtonWithText::ButtonWithText(const std::string& text, Style style, EventPropagation default_propagation)
    : Button(style, default_propagation)
{
	SetNewChild<Text>(text);
	SetClassId("ButtonWithText");
}


// ############################


class ScrollBarCentre : public yuika::Widget
{
	// https://learn.microsoft.com/en-us/windows/win32/controls/about-scroll-bars

	std::unique_ptr<yuika::ButtonWithText> m_thumb;
	yuika::Box::Direction m_direction;
	int m_factor;

  public:
	ScrollBarCentre(yuika::Box::Direction direction)
	{
		SetClassId("ScrollBarCentre");

		switch (direction)
		{
		case yuika::Box::Direction::Horizontal:
			m_thumb = std::make_unique<yuika::ButtonWithText>("-");
			m_thumb->SetStretch(false, true);
			break;
		case yuika::Box::Direction::Vertical:
			m_thumb = std::make_unique<yuika::ButtonWithText>("|");
			m_thumb->SetStretch(true, false);
			break;
		}

		m_thumb->SetClassId("ScrollBarThumb");

		m_factor = 0;
		m_direction = direction;
		SetStretch(true, true);
	}

	yuika::Vector OnMetric(yuika::LayoutApi& api, Metric m, yuika::Vector available_size) const override
	{
		switch (m)
		{
		case Metric::MinimumSize: return api.MinimumSize(*m_thumb);
		case Metric::SizeOn: return Widget::OnMetric(api, m, available_size);
		}
	}

	size_t GetChildrenNo() const override
	{
		return 1;
	}

	yuika::Widget::ChildInLayout GetChildInLayout(yuika::LayoutApi& api, size_t, yuika::Vector available_size,
	                                              yuika::Vector) const override
	{
		yuika::Vector pos = {};

		switch (m_direction)
		{
		case yuika::Box::Direction::Horizontal:
			pos.x = ((available_size.x - api.MinimumSize(*m_thumb).x) * m_factor) / 100;
			break;
		case yuika::Box::Direction::Vertical:
			pos.y = ((available_size.y - api.MinimumSize(*m_thumb).y) * m_factor) / 100;
			break;
		}

		return {*m_thumb, pos, api.SizeOn(*m_thumb, available_size), {}};
	}

	yuika::Widget& GetChild(size_t) const override
	{
		return *m_thumb;
	}

	void OnDraw(yuika::DrawApi& api, yuika::Rect available_rect) override
	{
		assert(available_rect.size.x >= api.MinimumSize(*this).x - api.Margin(*this).x);
		assert(available_rect.size.y >= api.MinimumSize(*this).y - api.Margin(*this).y);

		api.SetHitRectangle(available_rect);
		api.DrawRectangle(available_rect, yuika::DrawApi::SCROLL_BAR_BACKGROUND);
	}

	void SetScroll(yuika::Event::Scroll s)
	{
		yuika::Vector factor = {};

		if (s.content_size.x > s.view_size.x)
			factor.x = (s.position.x * 100) / (s.content_size.x - s.view_size.x);
		if (s.content_size.y > s.view_size.y)
			factor.y = (s.position.y * 100) / (s.content_size.y - s.view_size.y);

		switch (m_direction)
		{
		case yuika::Box::Direction::Horizontal: m_factor = factor.x; break;
		case yuika::Box::Direction::Vertical: m_factor = factor.y; break;
		}

		m_factor = std::min(std::max(m_factor, 0), 100);
		SetValidation(Validation::Draw, false); // TODO, check if actually changes
	}
};

yuika::ScrollBar::ScrollBar(Direction direction) : yuika::Box(direction)
{
	SetClassId("ScrollBar");

	AddNewChild<ButtonWithText>("<").SetClassId("ScrollBarButton");
	AddNewChild<ScrollBarCentre>(direction);
	AddNewChild<ButtonWithText>(">").SetClassId("ScrollBarButton");

	switch (direction)
	{
	case yuika::Box::Direction::Horizontal: SetStretch(true, false); break;
	case yuika::Box::Direction::Vertical: SetStretch(false, true); break;
	}
}

void yuika::ScrollBar::SetScroll(yuika::Event::Scroll scroll)
{
	dynamic_cast<ScrollBarCentre&>(GetChild(1)).SetScroll(scroll);
}
