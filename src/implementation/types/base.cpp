// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module;

#include <cassert>

#undef DrawState
#undef FindWindow

module pragma.gui;

import :types.base;

bool pragma::gui::is_valid(const pragma::gui::WIHandle &hEl) { return hEl.IsValid() && !hEl->IsRemovalScheduled(); }

pragma::gui::types::WIBase::WIBase()
    : CallbackHandler(), m_cursor(platform::Cursor::Shape::Default), m_color(util::ColorProperty::Create(colors::White)), m_bVisible(util::BoolProperty::Create(true)), m_bHasFocus(util::BoolProperty::Create(false)), m_bMouseInBounds(util::BoolProperty::Create(false)),
      m_scale {util::Vector2Property::Create(Vector2 {1.f, 1.f})}, m_class {util::register_global_string("wibase")}
{
	RegisterCallback<void>("OnFocusGained");
	RegisterCallback<void>("OnFocusKilled");
	RegisterCallback<void, ChangeSource>("OnPosChanged");
	RegisterCallback<void, ChangeSource>("OnSizeChanged");
	RegisterCallback<void, int32_t, int32_t>("OnCursorMoved");
	RegisterCallback<void>("Think");
	RegisterCallback<void>("OnPreRemove");
	RegisterCallback<void>("OnRemove");
	RegisterCallback<void, WIBase *>("OnChildAdded");
	RegisterCallback<void, WIBase *>("OnChildRemoved");
	RegisterCallback<void>("OnCursorEntered");
	RegisterCallback<void>("OnCursorExited");
	RegisterCallback<void>("OnFileDragEntered");
	RegisterCallback<void>("OnFileDragExited");
	RegisterCallback<void>("OnUpdated");
	RegisterCallback<void>("OnSkinApplied");
	RegisterCallback<void, WITooltip *>("OnShowTooltip");
	RegisterCallback<void, WITooltip *>("OnHideTooltip");
	RegisterCallbackWithOptionalReturn<util::EventReply, platform::MouseButton, platform::KeyState, platform::Modifier>("OnMouseEvent");
	RegisterCallbackWithOptionalReturn<util::EventReply>("OnMousePressed");
	RegisterCallbackWithOptionalReturn<util::EventReply>("OnMouseReleased");
	RegisterCallbackWithOptionalReturn<util::EventReply>("OnDoubleClick");
	RegisterCallbackWithOptionalReturn<util::EventReply, std::reference_wrapper<const platform::Joystick>, uint32_t, platform::KeyState>("OnJoystickEvent");
	RegisterCallbackWithOptionalReturn<util::EventReply, platform::Key, int, platform::KeyState, platform::Modifier>("OnKeyEvent");
	RegisterCallbackWithOptionalReturn<util::EventReply, int, platform::Modifier>("OnCharEvent");
	RegisterCallbackWithOptionalReturn<util::EventReply, Vector2, bool>("OnScroll");

	//auto hThis = GetHandle();
	m_bVisible->AddCallback([this](std::reference_wrapper<const bool> oldVisible, std::reference_wrapper<const bool> visible) {
		UpdateVisibility();
		UpdateParentAutoSizeToContents();
	});
	math::set_flag(m_stateFlags, StateFlags::ParentVisible);
}
pragma::gui::types::WIBase::~WIBase()
{
	WGUI::GetInstance().GetTooltipManager().Clear(*this);
	WGUI::GetInstance().GetAnimator().Cancel(*this);
	for(unsigned int i = 0; i < m_children.size(); i++) {
		if(m_children[i].IsValid())
			m_children[i]->Remove();
	}
	m_fade = nullptr;
}
pragma::gui::WGUI &pragma::gui::types::WIBase::GetSystem() const { return WGUI::GetInstance(); }
void pragma::gui::types::WIBase::UpdateParentAlignment()
{
	if(m_horizontalAlignment == Alignment::None && m_verticalAlignment == Alignment::None)
		return;
	auto *parent = GetParent();
	if(parent == nullptr)
		return;
	auto pos = GetPos();
	auto size = GetSize();
	const auto &parentSize = parent->GetSize();
	for(auto [i, alignment] : std::views::enumerate(std::array<Alignment, 2> {m_horizontalAlignment, m_verticalAlignment})) {
		switch(alignment) {
		case Alignment::Start:
			pos[i] = 0;
			break;
		case Alignment::End:
			pos[i] = parentSize[i] - size[i];
			break;
		case Alignment::Center:
			pos[i] = math::round(parentSize[i] / 2.f - size[i] / 2.f);
			break;
		case Alignment::Fill:
			pos[i] = 0;
			size[i] = parentSize[i];
			break;
		}
	}

	if(pos != GetPos())
		SetPos(pos);
	if(size != GetSize())
		SetSize(size);
}

void pragma::gui::types::WIBase::SetLocalRenderTransform(const math::ScaledTransform &transform) { m_localRenderTransform = std::make_unique<math::ScaledTransform>(transform); }
void pragma::gui::types::WIBase::ClearLocalRenderTransform() { m_localRenderTransform = nullptr; }
pragma::math::ScaledTransform *pragma::gui::types::WIBase::GetLocalRenderTransform() { return m_localRenderTransform.get(); }

void pragma::gui::types::WIBase::UpdateParentAutoSizeToContents()
{
	if(m_parent.expired() || math::is_flag_set(m_parent->m_stateFlags, StateFlags::AutoSizeToContentsX | StateFlags::AutoSizeToContentsY) == false || IsBackgroundElement())
		return;
	auto updateX = true;
	auto updateY = true;
	if(HasAnchor()) {
		// If we have an axis anchor enabled that would change our size,
		// we mustn't let our parent resize itself on that axis or we could end
		// up in an infinite recursion!
		float left, top, right, bottom;
		GetAnchor(left, top, right, bottom);
		if(left != right) // Horizontal axis anchor
			updateX = false;
		if(top != bottom) // Vertical axis anchor
			updateY = false;
	}
	m_parent->UpdateAutoSizeToContents(updateX, updateY);
}
void pragma::gui::types::WIBase::UpdateAutoSizeToContents(bool updateX, bool updateY)
{
	if(math::is_flag_set(m_stateFlags, StateFlags::AutoSizeToContentsX | StateFlags::AutoSizeToContentsY))
		SizeToContents(updateX && math::is_flag_set(m_stateFlags, StateFlags::AutoSizeToContentsX), updateY && math::is_flag_set(m_stateFlags, StateFlags::AutoSizeToContentsY), ChangeSource::Layout);
}
void pragma::gui::types::WIBase::UpdateParentThink()
{
	auto *parent = GetParent();
	math::set_flag(m_stateFlags, StateFlags::ParentUpdateIfInvisibleBit, parent ? parent->ShouldThinkIfInvisible() : false);

	for(auto &hChild : *GetChildren()) {
		if(is_valid(hChild) == false)
			continue;
		hChild->UpdateParentThink();
	}
}
void pragma::gui::types::WIBase::UpdateVisibility()
{
	auto *parent = GetParent();
	math::set_flag(m_stateFlags, StateFlags::ParentVisible, parent ? parent->IsVisible() : true);

	for(auto &hChild : *GetChildren()) {
		if(is_valid(hChild) == false)
			continue;
		hChild->UpdateVisibility();
	}

	// If we just became visible and we have an update schedule, we need to inform the GUI instance
	if(IsVisible() && (math::is_flag_set(m_stateFlags, StateFlags::UpdateScheduledBit) || ShouldThinkIfInvisible()))
		WGUI::GetInstance().m_bGUIUpdateRequired = true;

	UpdateThink();
	UpdateVisibilityUpdateState();

	if(!IsVisible())
		m_firstLayoutFrame = std::numeric_limits<size_t>::max();
}
void pragma::gui::types::WIBase::SetShouldScissor(bool b) { math::set_flag(m_stateFlags, StateFlags::ShouldScissorBit, b); }
bool pragma::gui::types::WIBase::GetShouldScissor() const { return math::is_flag_set(m_stateFlags, StateFlags::ShouldScissorBit); }
std::ostream &pragma::gui::types::WIBase::Print(std::ostream &stream) const
{
	auto &t = typeid(*this);
	stream << t.name();
	return stream;
}
pragma::platform::Cursor::Shape pragma::gui::types::WIBase::GetCursor() const { return m_cursor; }
void pragma::gui::types::WIBase::SetCursor(platform::Cursor::Shape cursor) { m_cursor = cursor; }
void pragma::gui::types::WIBase::RemoveSafely()
{
	SetVisible(false);
	SetParent(nullptr);
	WGUI::GetInstance().RemoveSafely(*this);
	math::set_flag(m_stateFlags, StateFlags::RemoveScheduledBit, true);
}
void pragma::gui::types::WIBase::RemoveOnRemoval(WIBase *other)
{
	if(other == nullptr)
		return;
	auto hOther = other->GetHandle();
	CallOnRemove(FunctionCallback<void>::Create([hOther]() {
		if(is_valid(hOther) == false)
			return;
		const_cast<WIBase *>(hOther.get())->Remove();
	}));
}
void pragma::gui::types::WIBase::UpdateVisibilityUpdateState()
{
	if(!math::is_flag_set(m_stateFlags, StateFlags::ScheduleUpdateOnVisible) || (!IsVisible() && !ShouldThinkIfInvisible()))
		return;
	math::set_flag(m_stateFlags, StateFlags::ScheduleUpdateOnVisible, false);
	WGUI::GetInstance().ScheduleElementForUpdate(*this);
}
void pragma::gui::types::WIBase::ScheduleUpdate()
{
	if(math::is_flag_set(m_stateFlags, StateFlags::IsBeingUpdated)) {
		math::set_flag(m_stateFlags, StateFlags::UpdateRequestedDuringUpdate);
		return;
	}
	//if(pragma::math::is_flag_set(m_stateFlags,StateFlags::UpdateScheduledBit))
	//	return;
	//if(m_lastThinkUpdateIndex == WGUI::GetInstance().GetLastThinkIndex())
	//	return;
	if(!IsVisible() && !ShouldThinkIfInvisible()) {
		math::set_flag(m_stateFlags, StateFlags::ScheduleUpdateOnVisible, true);
		return;
	}
	WGUI::GetInstance().ScheduleElementForUpdate(*this);
}
bool pragma::gui::types::WIBase::IsUpdateScheduled() const { return math::is_flag_set(m_stateFlags, StateFlags::UpdateScheduledBit); }
bool pragma::gui::types::WIBase::IsRemovalScheduled() const { return math::is_flag_set(m_stateFlags, StateFlags::RemoveScheduledBit); }
void pragma::gui::types::WIBase::SetAlignment(Alignment alignment)
{
	SetHorizontalAlignment(alignment);
	SetVerticalAlignment(alignment);
}
void pragma::gui::types::WIBase::SetHorizontalAlignment(Alignment alignment)
{
	m_horizontalAlignment = alignment;
	if(alignment == Alignment::Fill) // Fill is incompatible with auto-size
		SetAutoSizeToContents(false, ShouldAutoSizeToContentsY(), false);
	UpdateParentAlignment();
}
void pragma::gui::types::WIBase::SetVerticalAlignment(Alignment alignment)
{
	m_verticalAlignment = alignment;
	if(alignment == Alignment::Fill) // Fill is incompatible with auto-size
		SetAutoSizeToContents(ShouldAutoSizeToContentsX(), false, false);
	UpdateParentAlignment();
}
pragma::gui::Alignment pragma::gui::types::WIBase::GetHorizontalAlignment() const { return m_horizontalAlignment; }
pragma::gui::Alignment pragma::gui::types::WIBase::GetVerticalAlignment() const { return m_verticalAlignment; }
void pragma::gui::types::WIBase::SetElementStateFlags(ElementStateFlags state) { m_elementStateFlags = state; }
pragma::gui::ElementStateFlags pragma::gui::types::WIBase::GetElementStateFlags() const { return m_elementStateFlags; }
void pragma::gui::types::WIBase::SetElementState(ElementStateFlags state, bool enabled)
{
	if(!std::has_single_bit(math::to_integral(state)))
		throw std::invalid_argument {"Only single-bit flag is allowed."};
	if(enabled == math::is_flag_set(m_elementStateFlags, state))
		return;
	math::set_flag(m_elementStateFlags, state, enabled);
	if(HasStyleForState(state))
		RefreshSkin();
}
bool pragma::gui::types::WIBase::IsElementStateEnabled(ElementStateFlags state) const { return math::is_flag_set(m_elementStateFlags, state); }

bool pragma::gui::types::WIBase::GetMouseMovementCheckEnabled() { return math::is_flag_set(m_stateFlags, StateFlags::MouseCheckEnabledBit); }
void pragma::gui::types::WIBase::SetMouseMovementCheckEnabled(bool b)
{
	math::set_flag(m_stateFlags, StateFlags::MouseCheckEnabledBit, b);
	UpdateThink();
}
void pragma::gui::types::WIBase::Initialize() {}
void pragma::gui::types::WIBase::InitializeHandle()
{
	m_handle = util::to_shared_handle<WIBase>(std::shared_ptr<WIBase> {this, [](WIBase *) {}}); // Deletion is handled by WGUI class
}
const std::shared_ptr<void> &pragma::gui::types::WIBase::GetUserData() { return m_userData.at(0); }
const std::shared_ptr<void> &pragma::gui::types::WIBase::GetUserData2() { return m_userData.at(1); }
const std::shared_ptr<void> &pragma::gui::types::WIBase::GetUserData3() { return m_userData.at(2); }
const std::shared_ptr<void> &pragma::gui::types::WIBase::GetUserData4() { return m_userData.at(3); }
void pragma::gui::types::WIBase::SetUserData(const std::shared_ptr<void> &userData) { m_userData.at(0) = userData; }
void pragma::gui::types::WIBase::SetUserData2(const std::shared_ptr<void> &userData) { m_userData.at(1) = userData; }
void pragma::gui::types::WIBase::SetUserData3(const std::shared_ptr<void> &userData) { m_userData.at(2) = userData; }
void pragma::gui::types::WIBase::SetUserData4(const std::shared_ptr<void> &userData) { m_userData.at(3) = userData; }
pragma::gui::WIHandle pragma::gui::types::WIBase::GetHandle() const { return pragma::util::TWeakSharedHandle<WIBase> {m_handle}; }
void pragma::gui::types::WIBase::TrapFocus(bool b)
{
	if(math::is_flag_set(m_stateFlags, StateFlags::TrapFocusBit) == b)
		return;
	math::set_flag(m_stateFlags, StateFlags::TrapFocusBit, b);

	auto *window = GetRootWindow();
	if(!window)
		return;
	auto *elRoot = WGUI::GetInstance().FindWindowRootElement(*window);
	if(!elRoot)
		return;
	auto &focusTrapStack = elRoot->GetFocusTrapStack();
	if(b == true)
		focusTrapStack.push_back(this->GetHandle());
	else {
		for(auto it = focusTrapStack.begin(); it != focusTrapStack.end();) {
			auto &hEl = *it;
			if(!is_valid(hEl))
				it = focusTrapStack.erase(it);
			else if(hEl.get() == this) {
				focusTrapStack.erase(it);
				break;
			}
			else
				++it;
		}
	}
}
bool pragma::gui::types::WIBase::IsFocusTrapped() { return math::is_flag_set(m_stateFlags, StateFlags::TrapFocusBit); }
pragma::util::GString pragma::gui::types::WIBase::GetClass() const { return m_class; }
pragma::gui::TypeId pragma::gui::types::WIBase::GetTypeId() const
{
	auto typeId = WGUI::GetInstance().GetTypeFactory().FindTypeId(GetClass());
	if(typeId)
		return *typeId;
	return std::numeric_limits<TypeId>::max();
}
void pragma::gui::types::WIBase::CallOnRemove(CallbackHandle callback) { AddCallback("OnRemove", callback); }
void pragma::gui::types::WIBase::SetZPos(int zpos)
{
	m_zpos = zpos;
	WIBase *parent = GetParent();
	if(parent == nullptr)
		return;
	parent->UpdateChildOrder(this);
}
static void InsertGUIElement(std::vector<pragma::gui::WIHandle> &elements, const pragma::gui::WIHandle &hElement, std::optional<uint32_t> index)
{
	const pragma::gui::types::WIBase *pChild = hElement.get();
	if(elements.empty() || (index.has_value() && *index >= elements.size()))
		elements.push_back(hElement);
	else if(index.has_value())
		elements.insert(elements.begin() + *index, hElement);
	else {
		int zpos = pChild->GetZPos();
		int numElements = static_cast<int>(elements.size());
		for(int i = numElements - 1; i >= 0; i--) {
			if(pragma::gui::is_valid(elements[i])) {
				pragma::gui::types::WIBase *p = elements[i].get();
				if(zpos >= p->GetZPos()) {
					elements.insert(elements.begin() + i + 1, hElement);
					return;
				}
			}
		}
		elements.insert(elements.begin(), hElement);
	}
}
void pragma::gui::types::WIBase::UpdateChildOrder(WIBase *child)
{
	if(child != nullptr) {
		for(unsigned int i = 0; i < m_children.size(); i++) {
			WIHandle &hElement = m_children[i];
			if(hElement.IsValid()) {
				WIBase *pElement = hElement.get();
				if(pElement == child) {
					m_children.erase(m_children.begin() + i);
					InsertGUIElement(m_children, pElement->GetHandle(), {});
					break;
				}
			}
		}
		return;
	}
	std::vector<WIHandle> sorted;
	unsigned int numChildren = static_cast<unsigned int>(m_children.size());
	for(unsigned int i = 0; i < numChildren; i++) {
		WIHandle &hChild = m_children[i];
		if(hChild.IsValid())
			InsertGUIElement(sorted, hChild, {});
	}
	m_children = sorted;
}
int pragma::gui::types::WIBase::GetX() const { return m_pos.x; }
int pragma::gui::types::WIBase::GetY() const { return m_pos.y; }
int pragma::gui::types::WIBase::GetLeft() const { return GetX(); }
int pragma::gui::types::WIBase::GetTop() const { return GetY(); }
int pragma::gui::types::WIBase::GetRight() const { return GetX() + GetWidth(); }
int pragma::gui::types::WIBase::GetBottom() const { return GetY() + GetHeight(); }
void pragma::gui::types::WIBase::SetLeft(int32_t pos) { SetX(pos); }
void pragma::gui::types::WIBase::SetRight(int32_t pos) { SetLeft(pos - GetWidth()); }
void pragma::gui::types::WIBase::SetTop(int32_t pos) { SetY(pos); }
void pragma::gui::types::WIBase::SetBottom(int32_t pos) { SetTop(pos - GetHeight()); }
Vector2i pragma::gui::types::WIBase::GetEndPos() const { return Vector2i(GetRight(), GetBottom()); }
void pragma::gui::types::WIBase::SetX(int x, ChangeSource changeSource)
{
	if(x == GetX())
		return;
	SetPos(x, m_pos.y, changeSource);
}
void pragma::gui::types::WIBase::SetY(int y, ChangeSource changeSource)
{
	if(y == GetY())
		return;
	SetPos(m_pos.x, y, changeSource);
}
void pragma::gui::types::WIBase::SetDimensionPos(Axis axis, int value, ChangeSource changeSource)
{
	switch(axis) {
	case Axis::X:
		return SetX(value, changeSource);
	case Axis::Y:
		return SetY(value, changeSource);
	}
}
int32_t pragma::gui::types::WIBase::GetDimensionPos(Axis axis) const
{
	switch(axis) {
	case Axis::X:
		return GetX();
	case Axis::Y:
		return GetY();
	}
	std::unreachable();
	return 0;
}
void pragma::gui::types::WIBase::ApplyX(int x) { SetX(x, ChangeSource::Layout); }
void pragma::gui::types::WIBase::ApplyY(int y) { SetY(y, ChangeSource::Layout); }
void pragma::gui::types::WIBase::ApplyDimensionPos(Axis axis, int value)
{
	switch(axis) {
	case Axis::X:
		return ApplyX(value);
	case Axis::Y:
		return ApplyY(value);
	}
}
float pragma::gui::types::WIBase::GetAspectRatio() const
{
	auto h = GetHeight();
	return (h != 0) ? (GetWidth() / static_cast<float>(h)) : 1.f;
}
void pragma::gui::types::WIBase::SetWidth(int w, bool keepRatio, ChangeSource changeSource)
{
	if(w == GetWidth())
		return;
	auto h = m_size.y;
	if(keepRatio)
		h = w * (1.f / GetAspectRatio());
	SetSize(w, h, changeSource);
}
void pragma::gui::types::WIBase::SetHeight(int h, bool keepRatio, ChangeSource changeSource)
{
	if(h == GetHeight())
		return;
	auto w = m_size.x;
	if(keepRatio)
		w = h * GetAspectRatio();
	SetSize(w, h, changeSource);
}
void pragma::gui::types::WIBase::SetDimensionSize(Axis axis, int value, bool keepRatio, ChangeSource changeSource)
{
	switch(axis) {
	case Axis::X:
		return SetWidth(value, keepRatio, changeSource);
	case Axis::Y:
		return SetHeight(value, keepRatio, changeSource);
	}
}
int32_t pragma::gui::types::WIBase::GetDimensionSize(Axis axis) const
{
	switch(axis) {
	case Axis::X:
		return GetWidth();
	case Axis::Y:
		return GetHeight();
	}
	std::unreachable();
	return 0;
}
void pragma::gui::types::WIBase::ApplyWidth(int w)
{
	if(w == GetWidth())
		return;
	SetWidth(w, false, ChangeSource::Layout);
}
void pragma::gui::types::WIBase::ApplyHeight(int h)
{
	if(h == GetHeight())
		return;
	SetHeight(h, false, ChangeSource::Layout);
}
void pragma::gui::types::WIBase::ApplyDimensionSize(Axis axis, int value)
{
	switch(axis) {
	case Axis::X:
		return ApplyWidth(value);
	case Axis::Y:
		return ApplyHeight(value);
	}
}
int pragma::gui::types::WIBase::GetZPos() const { return m_zpos; }
float pragma::gui::types::WIBase::GetAlpha() const { return m_color->GetValue().a / 255.f; }
void pragma::gui::types::WIBase::SetLocalAlpha(float a)
{
	m_localAlpha = a;
	UpdateTransparencyState();
}
void pragma::gui::types::WIBase::UpdateTransparencyState() { math::set_flag(m_stateFlags, StateFlags::FullyTransparent, (GetAlpha() * m_localAlpha) == 0.f); }
bool pragma::gui::types::WIBase::IsFullyTransparent() const { return math::is_flag_set(m_stateFlags, StateFlags::FullyTransparent); }
void pragma::gui::types::WIBase::SetAlpha(float alpha)
{
	auto &col = GetColor();
	*m_color = Color(col.r, col.g, col.b, alpha * 255.f);
}
void pragma::gui::types::WIBase::GetMousePos(int *x, int *y) const
{
	auto *el = GetBaseRootElement();
	Vector2 cursorPos {};
	if(el) {
		cursorPos = el->GetCursorPos();
		Vector2i cur = GetAbsolutePos();
		cursorPos.x -= cur.x;
		cursorPos.y -= cur.y;
	}
	if(x != nullptr)
		*x = static_cast<int>(cursorPos.x);
	if(y != nullptr)
		*y = static_cast<int>(cursorPos.y);
}
void pragma::gui::types::WIBase::SizeToContents(bool x, bool y, ChangeSource changeSource)
{
	int width = 0;
	int height = 0;
	for(unsigned int i = 0; i < m_children.size(); i++) {
		WIHandle &child = m_children[i];
		if(is_valid(child) == false || child->IsBackgroundElement() || !child->IsSelfVisible())
			continue;
		WIBase *gui = child.get();
		int xChild, yChild, wChild, hChild;
		gui->GetPos(xChild, yChild);
		gui->GetSize(wChild, hChild);
		wChild += xChild;
		hChild += yChild;
		if(wChild > width)
			width = wChild;
		if(hChild > height)
			height = hChild;
	}
	if(x && y)
		SetSize(width, height, changeSource);
	else if(x)
		SetWidth(width, false, changeSource);
	else if(y)
		SetHeight(height, false, changeSource);
}
void pragma::gui::types::WIBase::ClampToBounds(Vector2i &pos) const
{
	auto endPos = GetSize();
	pos = glm::clamp(pos, Vector2i {0, 0}, endPos);
}
void pragma::gui::types::WIBase::ClampToBounds(Vector2i &pos, Vector2i &size) const
{
	auto endPos = pos + size;
	ClampToBounds(pos);
	ClampToBounds(endPos);
	endPos.x = math::max(pos.x, endPos.x);
	endPos.y = math::max(pos.y, endPos.y);
	size = endPos - pos;
}
void pragma::gui::types::WIBase::GetAbsoluteVisibleBounds(Vector2i &pos, Vector2i &size, Vector2i *optOutParentPos) const
{
	pos = GetPos();
	size = GetSize();

	auto endPos = pos + size;
	auto *parent = GetParent();
	Vector2i absParentPos {0, 0};
	while(parent) {
		parent->ClampToBounds(pos);
		parent->ClampToBounds(endPos);

		pos += parent->GetPos();
		endPos += parent->GetPos();
		absParentPos += parent->GetPos();
		parent = parent->GetParent();
	}

	endPos.x = math::max(endPos.x, pos.x);
	endPos.y = math::max(endPos.y, pos.y);
	if(optOutParentPos)
		*optOutParentPos = absParentPos;

	size = endPos - pos;
}
void pragma::gui::types::WIBase::GetVisibleBounds(Vector2i &pos, Vector2i &size) const
{
	Vector2i absParentPos;
	GetAbsoluteVisibleBounds(pos, size, &absParentPos);
	auto endPos = pos + size;
	pos -= absParentPos;
	endPos -= absParentPos;
	size = endPos - pos;
}
void pragma::gui::types::WIBase::ClampToVisibleBounds(Vector2i &pos) const
{
	Vector2i visPos, visSize;
	GetVisibleBounds(visPos, visSize);
	auto visEndPos = visPos + visSize;
	pos = glm::clamp(pos, visPos, visEndPos);
}
void pragma::gui::types::WIBase::ClampToVisibleBounds(Vector2i &pos, Vector2i &size) const
{
	Vector2i visPos, visSize;
	GetVisibleBounds(visPos, visSize);
	auto visEndPos = visPos + visSize;
	auto endPos = pos + size;

	pos = glm::clamp(pos, visPos, visEndPos);
	endPos = glm::clamp(endPos, visPos, visEndPos);
	size = endPos - pos;
}
void pragma::gui::types::WIBase::SetStencilEnabled(bool enabled) { math::set_flag(m_stateFlags, StateFlags::StencilEnabled, enabled); }
bool pragma::gui::types::WIBase::IsStencilEnabled() const { return math::is_flag_set(m_stateFlags, StateFlags::StencilEnabled); }
void pragma::gui::types::WIBase::SetIMETarget()
{
	auto *window = GetRootWindow();
	if(!window)
		return;
	Vector2i pos, size;
	GetAbsoluteVisibleBounds(pos, size);
	(*window)->SetPreeditCursorRectangle(pos.x, pos.y, size.x, size.y);
}
void pragma::gui::types::WIBase::ClearIMETarget()
{
	auto *window = GetRootWindow();
	if(!window)
		return;
	(*window)->ResetPreeditText();
}
void pragma::gui::types::WIBase::SetBackgroundElement(bool backgroundElement, bool autoAlignToParent)
{
	math::set_flag(m_stateFlags, StateFlags::IsBackgroundElement, backgroundElement);
	if(backgroundElement && autoAlignToParent) {
		//SetPos(0,0);
		//SetSize(GetParent()->GetSize());
		//SetAnchor(0.f,0.f,1.f,1.f);
		if(HasAnchor() == false)
			SetAlignment(Alignment::Fill);
		SetZPos(-100);
	}
}
bool pragma::gui::types::WIBase::IsBackgroundElement() const { return math::is_flag_set(m_stateFlags, StateFlags::IsBackgroundElement); }
void pragma::gui::types::WIBase::SetBaseElement(bool baseElement) { math::set_flag(m_stateFlags, StateFlags::IsBaseElement, baseElement); }
bool pragma::gui::types::WIBase::IsBaseElement() const { return math::is_flag_set(m_stateFlags, StateFlags::IsBaseElement); }
bool pragma::gui::types::WIBase::HasFocus() { return *m_bHasFocus; }
void pragma::gui::types::WIBase::RequestFocus()
{
	auto *elRoot = GetBaseRootElement();
	if(HasFocus()) {
		WGUI::GetInstance().IncrementFocusCount(elRoot);
		return;
	}
	if(elRoot && !WGUI::GetInstance().SetFocusedElement(this, elRoot))
		return;
	*m_bHasFocus = true;
	SetElementState(ElementStateFlags::Focused, true);
	OnFocusGained();
}
const pragma::util::PBoolProperty &pragma::gui::types::WIBase::GetFocusProperty() const { return m_bHasFocus; }
void pragma::gui::types::WIBase::KillFocus(bool bForceKill)
{
	if(!HasFocus() || (bForceKill == false && IsFocusTrapped() && IsVisible()))
		return;
	*m_bHasFocus = false;
	SetElementState(ElementStateFlags::Focused, false);
	auto *elRoot = GetBaseRootElement();
	if(elRoot)
		WGUI::GetInstance().SetFocusedElement(nullptr, elRoot);
	if(bForceKill == false) {
		if(elRoot)
			elRoot->RestoreTrappedFocus(this);
		/*
		WIBase *parent = GetParent();
		WIBase *root = WGUI::GetBaseElement();
		while(parent != nullptr && parent != root)
		{
			if(parent->IsFocusTrapped() && parent->IsVisible())
			{
				parent->RequestFocus();
				break;
			}
			parent = parent->GetParent();
		}
		*/
	}
	OnFocusKilled();
}
bool pragma::gui::types::WIBase::IsDescendant(WIBase *el)
{
	if(el == this)
		return false;
	std::vector<WIHandle> *children = GetChildren();
	for(unsigned int i = 0; i < children->size(); i++) {
		WIHandle &hChild = (*children)[i];
		if(hChild.IsValid()) {
			WIBase *child = hChild.get();
			if(child == el || child->IsDescendant(el))
				return true;
		}
	}
	return false;
}
bool pragma::gui::types::WIBase::IsDescendantOf(WIBase *el) { return el->IsDescendant(this); }
bool pragma::gui::types::WIBase::IsAncestor(WIBase *el)
{
	WIBase *parent = GetParent();
	WIBase *root = el->GetRootElement();
	while(parent != nullptr && parent != root) {
		if(parent == el)
			return true;
		parent = parent->GetParent();
	}
	return false;
}
bool pragma::gui::types::WIBase::IsAncestorOf(WIBase *el) { return el->IsAncestor(this); }
void pragma::gui::types::WIBase::OnFocusGained()
{
	CallCallbacks<void>("OnFocusGained");
	OnDescendantFocusGained(*this);
}
void pragma::gui::types::WIBase::OnFocusKilled()
{
	CallCallbacks<void>("OnFocusKilled");
	OnDescendantFocusKilled(*this);
}
void pragma::gui::types::WIBase::OnDescendantFocusGained(WIBase &el)
{
	auto *parent = GetParent();
	if(parent)
		parent->OnDescendantFocusGained(el);
}
void pragma::gui::types::WIBase::OnDescendantFocusKilled(WIBase &el)
{
	auto *parent = GetParent();
	if(parent)
		parent->OnDescendantFocusKilled(el);
}
const pragma::util::PBoolProperty &pragma::gui::types::WIBase::GetVisibilityProperty() const { return m_bVisible; }
bool pragma::gui::types::WIBase::IsParentVisible() const { return math::is_flag_set(m_stateFlags, StateFlags::ParentVisible); }
bool pragma::gui::types::WIBase::IsSelfVisible() const { return *m_bVisible && (m_color->GetValue().a > 0.f || math::is_flag_set(m_stateFlags, StateFlags::RenderIfZeroAlpha)); }
bool pragma::gui::types::WIBase::IsVisible() const { return (IsSelfVisible() && IsParentVisible()) ? true : false; }
void pragma::gui::types::WIBase::OnVisibilityChanged(bool) {}
pragma::gui::types::WIRoot *pragma::gui::types::WIBase::GetBaseRootElement()
{
	auto *el = GetRootElement();
	if(!el || typeid(*el) != typeid(WIRoot))
		return nullptr;
	return static_cast<WIRoot *>(el);
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::GetRootElement()
{
	auto *parent = GetParent();
	if(parent)
		return parent->GetRootElement();
	return this;
}
void pragma::gui::types::WIBase::SetParentAndUpdateWindow(WIBase *base, std::optional<uint32_t> childIndex)
{
	if(!base) {
		SetParent(nullptr, childIndex);
		return;
	}
	auto *window = base->GetRootWindow();
	auto *curWindow = GetRootWindow();
	if(curWindow == window)
		return SetParent(base, childIndex);

	WIHandle hFocused {};
	auto trapped = false;
	WIBase *elFocused = nullptr;
	std::unordered_set<WIBase *> traversed; // Used to prevent potential infinite loop
	for(;;) {
		elFocused = WGUI::GetInstance().GetFocusedElement(curWindow);
		if(!elFocused)
			break;
		if(traversed.find(elFocused) != traversed.end())
			break;
		traversed.insert(elFocused);
		if(elFocused == this || elFocused->IsDescendantOf(this)) {
			// The focused element is part of the new window, so we have to
			// kill the focus
			auto wasTrapped = elFocused->IsFocusTrapped();
			elFocused->TrapFocus(false);
			elFocused->KillFocus();

			if(!hFocused.IsValid()) {
				// We want to re-apply the focus once the element
				// has been assigned to the new window
				hFocused = elFocused->GetHandle();
				trapped = wasTrapped;
			}
		}
		else {
			// The focused element isn't part of the new window, so it can
			// keep the focus
			hFocused = WIHandle {};
			break;
		}
	}
	WGUI::GetInstance().ClearFocus(*this); // Force clear focus for this element and all descendants

	SetParent(base);
	SetAnchor(0, 0, 1, 1);

	if(hFocused.IsValid()) {
		if(trapped)
			hFocused->TrapFocus(true);
		hFocused->RequestFocus();
	}
}
prosper::Window *pragma::gui::types::WIBase::GetRootWindow()
{
	auto *el = GetRootElement();
	if(!el)
		return nullptr;
	return WGUI::GetInstance().FindWindow(*el);
}
void pragma::gui::types::WIBase::SetVisible(bool b)
{
	if(*m_bVisible == b || math::is_flag_set(m_stateFlags, StateFlags::RemoveScheduledBit))
		return;
	*m_bVisible = b;
	OnVisibilityChanged(b);
	if(m_parent)
		m_parent->OnChildVisibilityChanged(*this, b);
	if(b == false) {
		UpdateMouseInBounds();
		WIBase *el = WGUI::GetInstance().GetFocusedElement(GetRootWindow());
		if(el != nullptr && (el == this || el->IsDescendantOf(this))) {
			bool bTrapped = el->IsFocusTrapped();
			el->TrapFocus(false); // Temporarily disable trapping so we can kill the focus without having to force it. This will make sure the right parent element will regain its focus.
			el->KillFocus();
			if(bTrapped == true)
				el->TrapFocus(true);
		}
		else
			KillFocus();
	}
	else if(IsFocusTrapped())
		RequestFocus();
}
void pragma::gui::types::WIBase::Update()
{
	math::set_flag(m_stateFlags, StateFlags::IsBeingUpdated);
	DoUpdate();
	math::set_flag(m_stateFlags, StateFlags::UpdateScheduledBit, false);
	CallCallbacks("OnUpdated");
	math::set_flag(m_stateFlags, StateFlags::IsBeingUpdated, false);
	if(math::is_flag_set(m_stateFlags, StateFlags::UpdateRequestedDuringUpdate)) {
		math::set_flag(m_stateFlags, StateFlags::UpdateRequestedDuringUpdate, false);
		ScheduleUpdate();
	}
}
void pragma::gui::types::WIBase::OnFirstThink() {}
void pragma::gui::types::WIBase::DoUpdate() {}
const Vector2i &pragma::gui::types::WIBase::GetPos() const { return m_pos; }
void pragma::gui::types::WIBase::GetPos(int &x, int &y) const
{
	x = m_pos.x;
	y = m_pos.y;
}
Vector2 pragma::gui::types::WIBase::GetCenter() const { return Vector2 {GetCenterX(), GetCenterY()}; }
float pragma::gui::types::WIBase::GetCenterX() const { return GetX() + GetHalfWidth(); }
float pragma::gui::types::WIBase::GetCenterY() const { return GetY() + GetHalfHeight(); }
void pragma::gui::types::WIBase::SetCenterPos(const Vector2i &pos)
{
	Vector2 centerPos {pos.x, pos.y};
	centerPos -= GetHalfSize();
	SetPos(centerPos.x, centerPos.y);
}
void pragma::gui::types::WIBase::CenterToParent(bool applyAnchor)
{
	auto *parent = GetParent();
	if(parent == nullptr)
		return;
	SetCenterPos(parent->GetHalfSize());
	if(applyAnchor)
		SetAnchor(0.5f, 0.5f, 0.5f, 0.5f);
}
void pragma::gui::types::WIBase::CenterToParentX()
{
	auto *parent = GetParent();
	if(parent == nullptr)
		return;
	SetX(parent->GetHalfWidth() - GetHalfWidth());
}
void pragma::gui::types::WIBase::CenterToParentY()
{
	auto *parent = GetParent();
	if(parent == nullptr)
		return;
	SetY(parent->GetHalfHeight() - GetHalfHeight());
}
Vector2 pragma::gui::types::WIBase::GetHalfSize() const { return Vector2 {GetHalfWidth(), GetHalfHeight()}; }
float pragma::gui::types::WIBase::GetHalfWidth() const { return GetWidth() * 0.5f; }
float pragma::gui::types::WIBase::GetHalfHeight() const { return GetHeight() * 0.5f; }
Mat4 pragma::gui::types::WIBase::GetRelativePose(float x, float y) const
{
	Vector4 pos {x * 2.f, y * 2.f, 0.f, 1.f};
	if(m_rotationMatrix)
		return (*m_rotationMatrix * glm::gtc::translate(Vector3 {pos.x, pos.y, pos.z}));
	return glm::gtc::translate(Vector3 {pos.x, pos.y, pos.z});
}
Mat4 pragma::gui::types::WIBase::GetAbsolutePose(float x, float y) const
{
	auto *parent = GetParent();
	if(!parent)
		return GetRelativePose(x, y);
	return parent->GetAbsolutePose(GetX(), GetY()) * GetRelativePose(x, y);
}
Mat4 pragma::gui::types::WIBase::GetAbsolutePose() const { return GetAbsolutePose(0.f, 0.f); }
Vector2 pragma::gui::types::WIBase::GetRelativePos(const Vector2 &absPos) const
{
	auto tmp = absPos;
	AbsolutePosToRelative(tmp);
	return tmp;
}
Vector2 pragma::gui::types::WIBase::GetAbsolutePos(const Vector2 &localPos, bool includeRotation) const
{
	if(!includeRotation)
		return GetAbsolutePos(includeRotation) + localPos;
	auto pose = GetAbsolutePose() * glm::gtc::translate(Vector3 {localPos * 2.f, 0.f});
	return Vector2 {pose[3][0], pose[3][1]} / 2.f;
}
Vector2 pragma::gui::types::WIBase::GetAbsolutePos(bool includeRotation) const
{
	if(!includeRotation) {
		auto pos = GetPos();
		auto *parent = GetParent();
		if(parent)
			pos += parent->GetAbsolutePos(includeRotation);
		return pos;
	}
	auto pose = GetAbsolutePose();
	return Vector2 {pose[3][0], pose[3][1]} / 2.f;
}
void pragma::gui::types::WIBase::SetAbsolutePos(const Vector2 &pos)
{
	auto tmp = pos;
	if(m_parent.IsValid())
		m_parent->AbsolutePosToRelative(tmp);
	SetPos(tmp);
}
std::vector<pragma::gui::WIHandle> *pragma::gui::types::WIBase::GetChildren() { return &m_children; }
void pragma::gui::types::WIBase::GetChildren(const std::string &className, std::vector<WIHandle> &children)
{
	for(unsigned int i = 0; i < m_children.size(); i++) {
		WIHandle &hChild = m_children[i];
		if(hChild.IsValid() && string::compare<std::string_view>(hChild->GetClass(), className, false))
			children.push_back(hChild);
	}
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::GetFirstChild(const std::string &className)
{
	for(unsigned int i = 0; i < m_children.size(); i++) {
		WIHandle &hChild = m_children[i];
		if(hChild.IsValid() && string::compare<std::string_view>(hChild->GetClass(), className, false))
			return hChild.get();
	}
	return nullptr;
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::GetFirstChildByName(const std::string &name)
{
	for(unsigned int i = 0; i < m_children.size(); i++) {
		WIHandle &hChild = m_children[i];
		if(hChild.IsValid() && string::compare(hChild->GetName(), name, false))
			return hChild.get();
	}
	return nullptr;
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::GetChild(unsigned int idx)
{
	unsigned int j = 0;
	for(unsigned int i = 0; i < m_children.size(); i++) {
		WIHandle &hChild = m_children[i];
		if(hChild.IsValid() && j++ == idx)
			return hChild.get();
	}
	return nullptr;
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::GetChild(const std::string &className, unsigned int idx)
{
	unsigned int j = 0;
	for(unsigned int i = 0; i < m_children.size(); i++) {
		WIHandle &hChild = m_children[i];
		if(hChild.IsValid() && string::compare<std::string_view>(hChild->GetClass(), className, false) && j++ == idx)
			return hChild.get();
	}
	return nullptr;
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::FindChildByName(const std::string &name)
{
	std::vector<WIHandle>::iterator it;
	for(it = m_children.begin(); it != m_children.end(); it++) {
		WIHandle &hChild = *it;
		if(hChild.IsValid() && string::compare<std::string_view>(hChild->GetName(), name, false))
			return hChild.get();
	}
	return nullptr;
}
void pragma::gui::types::WIBase::FindChildrenByName(const std::string &name, std::vector<WIHandle> &children)
{
	std::vector<WIHandle>::iterator it;
	for(it = m_children.begin(); it != m_children.end(); it++) {
		WIHandle &hChild = *it;
		if(hChild.IsValid() && string::compare(hChild->GetName(), name, false))
			children.push_back(hChild);
	}
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::FindDescendantByName(const std::string &name)
{
	if(string::compare(GetName(), name, false))
		return this;
	for(auto &hChild : m_children) {
		if(hChild.IsValid() == false)
			continue;
		auto *r = hChild->FindDescendantByName(name);
		if(r != nullptr)
			return r;
	}
	return nullptr;
}
void pragma::gui::types::WIBase::FindDescendantsByName(const std::string &name, std::vector<WIHandle> &children)
{
	if(string::compare(GetName(), name, false))
		children.push_back(GetHandle());
	for(auto &hChild : m_children) {
		if(hChild.IsValid() == false)
			continue;
		hChild->FindDescendantsByName(name, children);
	}
}
const Color &pragma::gui::types::WIBase::GetColor() const { return *m_color; }
const std::shared_ptr<pragma::util::ColorProperty> &pragma::gui::types::WIBase::GetColorProperty() const { return m_color; }
void pragma::gui::types::WIBase::SetColor(const Vector4 &col) { SetColor(col.r, col.g, col.b, col.a); }
void pragma::gui::types::WIBase::SetColor(const Color &col) { SetColor(static_cast<float>(col.r) / 255.f, static_cast<float>(col.g) / 255.f, static_cast<float>(col.b) / 255.f, static_cast<float>(col.a) / 255.f); }
void pragma::gui::types::WIBase::SetColor(float r, float g, float b, float a) { *m_color = Color(r * 255.f, g * 255.f, b * 255.f, a * 255.f); }
void pragma::gui::types::WIBase::SetPos(const Vector2i &pos) { SetPos(pos.x, pos.y); }
void pragma::gui::types::WIBase::SetPos(int x, int y, ChangeSource changeSource)
{
	if(x == m_pos.x && y == m_pos.y && changeSource != ChangeSource::User)
		return;
	auto oldPos = m_pos;
	m_pos = {x, y};
	if(changeSource == ChangeSource::Layout) {
		if(m_firstLayoutFrame == std::numeric_limits<size_t>::max())
			m_firstLayoutFrame = WGUI::GetInstance().GetLastThinkIndex();
		WGUI::GetInstance().GetAnimator().OnLayoutPosChanged(*this, oldPos, m_pos);
	}
	for(auto &pair : m_attachments)
		pair.second->UpdateAbsolutePosition();
	if(changeSource != ChangeSource::Layout)
		UpdateAnchorOffsets(Anchor::EdgeFlags::Left | Anchor::EdgeFlags::Right | Anchor::EdgeFlags::Top | Anchor::EdgeFlags::Bottom);
	CallCallbacks<void, ChangeSource>("OnPosChanged", changeSource);

	UpdateParentAutoSizeToContents();
	OnPosChanged(oldPos, changeSource);
	if(m_parent)
		m_parent->OnChildPosChanged(*this, oldPos, changeSource);
}
void pragma::gui::types::WIBase::OnPosChanged(const Vector2i &oldPos, ChangeSource changedSource) {}

const Vector2 &pragma::gui::types::WIBase::GetRenderOffset() const { return m_translate + m_flipOffset; }
Vector2i pragma::gui::types::WIBase::GetRenderOffsetPx() const
{
	auto o = GetRenderOffset();
	return {static_cast<int32_t>(std::round(o.x)), static_cast<int32_t>(std::round(o.y))};
}
void pragma::gui::types::WIBase::SetTranslate(Vector2 translate) { m_translate = translate; }
Vector2 pragma::gui::types::WIBase::GetTranslate() const { return m_translate; }
void pragma::gui::types::WIBase::SetFlipOffset(Vector2 flipOffset) { m_flipOffset = flipOffset; }
Vector2 pragma::gui::types::WIBase::GetFlipOffset() const { return m_flipOffset; }
bool pragma::gui::types::WIBase::HasSettledLayout() const
{
	// wait for layout
	return m_firstLayoutFrame != std::numeric_limits<size_t>::max() && WGUI::GetInstance().GetLastThinkIndex() >= m_firstLayoutFrame + 3;
}

void pragma::gui::types::WIBase::OnChildSizeChanged(WIBase &child, const Vector2i &oldSize, ChangeSource changedSource) {}
void pragma::gui::types::WIBase::OnChildPosChanged(WIBase &child, const Vector2i &oldPos, ChangeSource changedSource) {}
void pragma::gui::types::WIBase::OnChildDeleted(WIBase &child) {}
void pragma::gui::types::WIBase::OnChildVisibilityChanged(WIBase &child, bool visible) {}
void pragma::gui::types::WIBase::ApplyPos(const Vector2i &pos) { ApplyPos(pos.x, pos.y); }
void pragma::gui::types::WIBase::ApplyPos(int x, int y) { SetPos(x, y, ChangeSource::Layout); }
pragma::math::intersection::Intersect pragma::gui::types::WIBase::IsInBounds(int x, int y, int w, int h) const
{
	Vector3 minA {x, y, 0.f};
	Vector3 maxA {x + w, y + h, 0.f};
	Vector3 minB {0.f, 0.f, 0.f};
	Vector3 maxB {GetWidth(), GetHeight(), 0.f};
	return math::intersection::aabb_aabb(minA, maxA, minB, maxB);
}
int pragma::gui::types::WIBase::GetWidth() const { return m_size.x; }
int pragma::gui::types::WIBase::GetHeight() const { return m_size.y; }
const Vector2i &pragma::gui::types::WIBase::GetSize() const { return m_size; }
void pragma::gui::types::WIBase::GetSize(int &w, int &h)
{
	w = m_size.x;
	h = m_size.y;
}
void pragma::gui::types::WIBase::SetSize(const Vector2i &size) { SetSize(size.x, size.y); }
void pragma::gui::types::WIBase::SetSize(int x, int y, ChangeSource changeSource)
{
#ifdef WGUI_ENABLE_SANITY_EXCEPTIONS
	if(x < 0 || y < 0)
		throw std::logic_error("Negative size not allowed!");
#endif
	std::tie(x, y) = ClampSize(x, y);

	if(x == m_size.x && y == m_size.y && changeSource != ChangeSource::User)
		return;

	auto oldSize = m_size;
	m_size.x = x;
	m_size.y = y;
	for(auto &pair : m_attachments)
		pair.second->UpdateAbsolutePosition();
	if(changeSource != ChangeSource::Layout)
		UpdateAnchorOffsets(Anchor::EdgeFlags::Left | Anchor::EdgeFlags::Right | Anchor::EdgeFlags::Top | Anchor::EdgeFlags::Bottom);
	UpdateAnchorTransform(true);
	CallCallbacks<void, ChangeSource>("OnSizeChanged", changeSource);
	auto hasAutoAlignChild = false;
	for(auto &hChild : m_children) {
		if(is_valid(hChild) == false)
			continue;
		hChild->UpdateAnchorTransform();

		if(hChild->m_horizontalAlignment != Alignment::None || hChild->m_verticalAlignment != Alignment::None)
			hasAutoAlignChild = true;
	}

	if(hasAutoAlignChild) {
		for(auto &hChild : m_children) {
			if(is_valid(hChild) == false)
				continue;
			hChild->UpdateParentAlignment();
		}
	}
	UpdateParentAutoSizeToContents();
	OnSizeChanged(oldSize, changeSource);
	if(m_parent)
		m_parent->OnChildSizeChanged(*this, oldSize, changeSource);
}
void pragma::gui::types::WIBase::OnSizeChanged(const Vector2i &oldSize, ChangeSource changedSource) {}
void pragma::gui::types::WIBase::ApplySize(const Vector2i &size) { ApplySize(size.x, size.y); }
void pragma::gui::types::WIBase::ApplySize(int x, int y) { SetSize(x, y, ChangeSource::Layout); }

int32_t pragma::gui::types::WIBase::GetMinWidth() const { return m_minSize.x; }
int32_t pragma::gui::types::WIBase::GetMinHeight() const { return m_minSize.y; }
void pragma::gui::types::WIBase::ClampSize()
{
	auto curSize = GetSize();
	auto newSize = curSize;
	newSize.x = ClampWidth(newSize.x);
	newSize.y = ClampHeight(newSize.y);
	if(newSize == curSize)
		return;
	SetSize(newSize.x, newSize.y, ChangeSource::Layout);
}
void pragma::gui::types::WIBase::SetMinWidth(int32_t w)
{
	m_minSize.x = w;
	ClampSize();
}
void pragma::gui::types::WIBase::SetMinHeight(int32_t h)
{
	m_minSize.y = h;
	ClampSize();
}
void pragma::gui::types::WIBase::SetMinSize(Vector2i size)
{
	m_minSize = size;
	ClampSize();
}
std::optional<int32_t> pragma::gui::types::WIBase::GetMaxWidth() const { return m_maxWidth; }
std::optional<int32_t> pragma::gui::types::WIBase::GetMaxHeight() const { return m_maxHeight; }
void pragma::gui::types::WIBase::SetMaxWidth(std::optional<int32_t> w)
{
	m_maxWidth = w;
	ClampSize();
}
void pragma::gui::types::WIBase::SetMaxHeight(std::optional<int32_t> h)
{
	m_maxHeight = h;
	ClampSize();
}
void pragma::gui::types::WIBase::SetMaxSize(Vector2i size)
{
	m_maxWidth = size.x;
	m_maxHeight = size.y;
	ClampSize();
}
int32_t pragma::gui::types::WIBase::ClampWidth(int32_t w) const
{
	w = math::max(w, m_minSize.x);
	if(m_maxWidth)
		w = math::min(w, *m_maxWidth);
	return w;
}
int32_t pragma::gui::types::WIBase::ClampHeight(int32_t h) const
{
	h = math::max(h, m_minSize.y);
	if(m_maxHeight)
		h = math::min(h, *m_maxHeight);
	return h;
}
std::pair<int32_t, int32_t> pragma::gui::types::WIBase::ClampSize(int32_t w, int32_t h) const
{
	w = ClampWidth(w);
	h = ClampHeight(h);
	return {w, h};
}

Mat4 pragma::gui::types::WIBase::GetTransformPose(const Vector2i &origin, int w, int h, const Mat4 &poseParent, const Vector2 &scale) const
{
	Vector3 normOrigin {(origin.x) * 2, (origin.y) * 2, 0.f};
	Vector3 normScale {m_size.x * scale.x, m_size.y * scale.y, 0};

	if(!m_rotationMatrix)
		return poseParent * glm::gtc::scale(glm::gtc::translate(normOrigin), normScale);

	auto t = glm::gtc::translate(normOrigin);
	auto s = glm::gtc::scale(normScale);
	auto &r = *m_rotationMatrix;
	auto m = t * r * s;
	return poseParent * m;
}
void pragma::gui::types::WIBase::SetScale(const Vector2 &scale) { *m_scale = scale; }
void pragma::gui::types::WIBase::SetScale(float x, float y) { SetScale(Vector2 {x, y}); }
const Vector2 &pragma::gui::types::WIBase::GetScale() const { return *m_scale; }
const pragma::util::PVector2Property &pragma::gui::types::WIBase::GetScaleProperty() const { return m_scale; }
Mat4 pragma::gui::types::WIBase::GetTransformPose(int w, int h, const Mat4 &poseParent) const { return GetTransformPose(m_pos, w, h, poseParent); }
Mat4 pragma::gui::types::WIBase::GetTransformPose(int w, int h) const { return GetTransformPose(m_pos, w, h, umat::identity()); }
Mat4 pragma::gui::types::WIBase::GetTranslationPose(const Vector2i &origin, int w, int h, const Mat4 &poseParent) const
{
	math::ScaledTransform pose {};
	pose.SetOrigin(Vector3 {(origin.x) * 2, (origin.y) * 2, 0.f});
	return poseParent * pose.ToMatrix();
}
Mat4 pragma::gui::types::WIBase::GetTranslationPose(int w, int h, const Mat4 &poseParent) const { return GetTranslationPose(m_pos, w, h, poseParent); }
Mat4 pragma::gui::types::WIBase::GetTranslationPose(int w, int h) const { return GetTranslationPose(w, h, umat::identity()); }
Mat4 pragma::gui::types::WIBase::GetScaledMatrix(int w, int h, const Mat4 &poseParent) const
{
	Vector3 scale(m_size.x, m_size.y, 0);
	return glm::gtc::scale(poseParent, scale);
}
Mat4 pragma::gui::types::WIBase::GetScaledMatrix(int w, int h) const
{
	Mat4 mat(1.0f);
	return GetScaledMatrix(w, h, mat);
}
void pragma::gui::types::WIBase::Render(const DrawInfo &drawInfo, DrawState &drawState, const Mat4 &matDraw, const Vector2 &scale, uint32_t testStencilLevel, StencilPipeline stencilPipeline)
{
	if(stencilPipeline == StencilPipeline::Test)
		return;

	// We don't actually render the element, but it still needs to be drawn to the stencil buffer
	auto *shader = WGUI::GetInstance().GetShader<shaders::ShaderType::Stencil>();
	assert(shader != nullptr);
	auto &context = WGUI::GetInstance().GetContext();
	prosper::ShaderBindState bindState {*drawInfo.commandBuffer};
	if(shader->RecordBeginDraw(bindState, drawState, drawInfo.size.x, drawInfo.size.y, stencilPipeline, math::is_flag_set(drawInfo.flags, DrawInfo::Flags::Msaa)) == true) {
		shader->RecordDraw(bindState, {matDraw, Vector4 {}, ElementData::ToViewportSize(drawInfo.size)}, testStencilLevel);
		shader->RecordEndDraw(bindState);
	}
}
const std::string &pragma::gui::types::WIBase::GetName() const { return m_name; }
void pragma::gui::types::WIBase::SetName(const std::string &name) { m_name = name; }
void pragma::gui::types::WIBase::OnCursorMoved(int x, int y) { CallCallbacks<void, int32_t, int32_t>("OnCursorMoved", x, y); }
void pragma::gui::types::WIBase::SetSkin(std::string skinName)
{
	WISkin *skin = WGUI::GetInstance().GetSkin(skinName);
	if(skin != nullptr && m_skin == skin)
		return;
	ResetSkin();
	m_skin = skin;
	OnSkinChanged();
}
std::optional<std::string> pragma::gui::types::WIBase::GetSkinName() const
{
	if(!m_skin)
		return {};
	return m_skin->GetIdentifier();
}
void pragma::gui::types::WIBase::ResetSkin()
{
	if(math::is_flag_set(m_stateFlags, StateFlags::SkinAppliedBit) == true) {
		if(m_skin != nullptr)
			m_skin->Release(*this);
		else {
			WISkin *skinCurrent = WGUI::GetInstance().GetSkin();
			if(skinCurrent != nullptr)
				skinCurrent->Release(*this);
		}
		math::set_flag(m_stateFlags, StateFlags::SkinAppliedBit, false);
		UpdateThink();
	}
	m_skin = nullptr;
	std::vector<WIHandle> *children = GetChildren();
	for(unsigned int i = 0; i < children->size(); i++) {
		WIHandle &hChild = (*children)[i];
		if(hChild.IsValid())
			hChild->ResetSkin();
	}
	OnSkinChanged();
}
void pragma::gui::types::WIBase::SetRemoveOnParentRemoval(bool b) { math::set_flag(m_stateFlags, StateFlags::DontRemoveOnParentRemoval, !b); }
void pragma::gui::types::WIBase::OnSkinApplied() {}
void pragma::gui::types::WIBase::OnSkinChanged() {}
void pragma::gui::types::WIBase::InvalidateSkin()
{
	math::set_flag(m_stateFlags, StateFlags::SkinAppliedBit, false);
	for(auto &hChild : m_children)
		if(hChild.IsValid())
			hChild->InvalidateSkin();
}
void pragma::gui::types::WIBase::RefreshSkin()
{
	if(m_skin == nullptr)
		return;
	InvalidateSkin();
	ApplySkin();
}
void pragma::gui::types::WIBase::ApplySkin(WISkin *skin)
{
	if(math::is_flag_set(m_stateFlags, StateFlags::SkinAppliedBit) == true)
		return;
	math::set_flag(m_stateFlags, StateFlags::SkinAppliedBit, true);
	UpdateThink();
	auto *oldSkin = m_skin;
	if(m_skin == nullptr)
		m_skin = skin;
	if(m_skin == nullptr) {
		auto *parent = GetParent();
		if(parent)
			m_skin = parent->GetSkin();
	}
	if(m_skin == nullptr)
		m_skin = WGUI::GetInstance().GetSkin();
	if(m_skin != nullptr)
		m_skin->Initialize(*this);
	std::vector<WIHandle> *children = GetChildren();
	for(unsigned int i = 0; i < children->size(); i++) {
		WIHandle &hChild = (*children)[i];
		if(hChild.IsValid())
			hChild->ApplySkin(m_skin);
	}
	OnSkinApplied();
	if(math::is_flag_set(m_stateFlags, StateFlags::SkinCallbacksEnabled))
		CallCallbacks<void>("OnSkinApplied");

	if(oldSkin != m_skin)
		OnSkinChanged();
}
void pragma::gui::types::WIBase::SetSkinCallbacksEnabled(bool enabled) { math::set_flag(m_stateFlags, StateFlags::SkinCallbacksEnabled, enabled); }
pragma::gui::WISkin *pragma::gui::types::WIBase::GetSkin()
{
	if(m_skin)
		return m_skin;
	auto *parent = GetParent();
	return parent ? parent->GetSkin() : WGUI::GetInstance().GetSkin();
}
void pragma::gui::types::WIBase::ApplyStyle(Style &style) {}
void pragma::gui::types::WIBase::SetThinkIfInvisible(bool bThinkIfInvisible)
{
	math::set_flag(m_stateFlags, StateFlags::UpdateIfInvisibleBit, bThinkIfInvisible);
	UpdateParentThink();
	UpdateVisibilityUpdateState();
}
bool pragma::gui::types::WIBase::ShouldThinkIfInvisible() const { return math::is_flag_set(m_stateFlags, StateFlags::UpdateIfInvisibleBit | StateFlags::ParentUpdateIfInvisibleBit); }
void pragma::gui::types::WIBase::SetRenderIfZeroAlpha(bool renderIfZeroAlpha) { math::set_flag(m_stateFlags, StateFlags::RenderIfZeroAlpha, renderIfZeroAlpha); }
void pragma::gui::types::WIBase::UpdateCursorMove(int x, int y)
{
	if(math::is_flag_set(m_stateFlags, StateFlags::MouseCheckEnabledBit) == false)
		return;
	if(x != m_lastMouseX || y != m_lastMouseY) {
		OnCursorMoved(x, y);
		m_lastMouseX = x;
		m_lastMouseY = y;
	}
}
void pragma::gui::types::WIBase::Think(const std::shared_ptr<prosper::IPrimaryCommandBuffer> &drawCmd)
{
	if(math::is_flag_set(m_stateFlags, StateFlags::RemoveScheduledBit) == true)
		return;
	//if(pragma::math::is_flag_set(m_stateFlags,StateFlags::UpdateScheduledBit) == true)
	//	Update();
	ApplySkin();
	//if(*m_bHasFocus == true)
	if(WGUI::GetInstance().IsHoverCheckEnabled())
	{
		auto *window = GetRootWindow();
		if(window) {
			auto *el = GetBaseRootElement();
			if((*window)->IsFocused() || (el && el->IsMainFileHovering()))
				UpdateChildrenMouseInBounds();
		}
	}

	if(math::is_flag_set(m_stateFlags, StateFlags::MouseCheckEnabledBit) && IsVisible() && WGUI::GetInstance().IsCursorMoveCheckEnabled()) {
		int x, y;
		GetMousePos(&x, &y);
		UpdateCursorMove(x, y);
	}
	if(m_fade != nullptr) {
		float a = GetAlpha();
		float aTarget = m_fade->alphaTarget;
		float tDelta = static_cast<float>(WGUI::GetInstance().GetDeltaTime());
		if(tDelta < m_fade->timeLeft) {
			a += (aTarget - a) * (tDelta / m_fade->timeLeft);
			m_fade->timeLeft -= tDelta;
		}
		else
			a = aTarget;
		SetAlpha(a);
		if(a == aTarget) {
			if(m_fade->removeOnFaded == true) {
				Remove();
				return;
			}
			m_fade = nullptr;
			UpdateThink();
		}
	}
	CallCallbacks<void>("Think");
	if(math::is_flag_set(m_stateFlags, StateFlags::FirstThink) == false) {
		math::set_flag(m_stateFlags, StateFlags::FirstThink);
		OnFirstThink();
	}
}
void pragma::gui::types::WIBase::CalcBounds(const Mat4 &mat, int32_t w, int32_t h, Vector2i &outPos, Vector2i &outSize)
{
	outSize = Vector2i(mat[0][0], mat[1][1]);
	outPos = Vector2i(mat[3][0] / 2.f, mat[3][1] / 2.f);
}
void pragma::gui::types::WIBase::ResetRotation() { m_rotationMatrix = nullptr; }
void pragma::gui::types::WIBase::SetRotation(math::Degree angle, const Vector2 &pivot)
{
	Mat4 r = glm::gtc::translate(Vector3 {pivot * 2.f, 0.f});
	r = r * umat::create(uquat::create(EulerAngles {0.f, 0.f, angle}));
	r = r * glm::gtc::translate(Vector3 {-pivot * 2.f, 0.f});
	SetRotation(r);
}
void pragma::gui::types::WIBase::SetRotation(const Mat4 &rotationMatrix) { m_rotationMatrix = std::make_unique<Mat4>(rotationMatrix); }
const Mat4 *pragma::gui::types::WIBase::GetRotationMatrix() const { return m_rotationMatrix.get(); }

void pragma::gui::types::WIBase::Draw(const DrawInfo &drawInfo, DrawState &drawState, const Vector2i &offsetParent, const Vector2i &scissorOffset, const Vector2i &scissorSize, const Vector2 &scale, uint32_t testStencilLevel)
{
	const auto w = drawInfo.size.x;
	const auto h = drawInfo.size.y;
	const auto &origin = drawInfo.offset + GetRenderOffsetPx();

	auto rootPose = drawInfo.transform;
	auto useScissor = math::is_flag_set(drawInfo.flags, DrawInfo::Flags::UseScissor);
	auto useStencilGlobal = math::is_flag_set(drawInfo.flags, DrawInfo::Flags::UseStencil);
	auto dontSkipIfOutOfBounds = math::is_flag_set(drawInfo.flags, DrawInfo::Flags::DontSkipIfOutOfBounds);
	if(m_rotationMatrix) {
		useScissor = false;
		useStencilGlobal = true;
		dontSkipIfOutOfBounds = true; // We don't have a way for checking rotated bounds at the moment, so we'll skip the boundary check
	}
	const auto &postTransform = drawInfo.postTransform;

	auto poseDraw = GetTransformPose(origin, w, h, rootPose, scale);
	if(postTransform.has_value())
		poseDraw = *postTransform * poseDraw;

	auto matDraw = poseDraw;
	auto skipOutOfBounds = (useScissor || useStencilGlobal) && !dontSkipIfOutOfBounds;
	if(skipOutOfBounds) {
		// Check if the element is outside the scissor bounds.
		// If that's the case, we can skip rendering it (and
		// all its children) altogether.

		// Calc (absolute) element position and size from Matrix
		Vector2i pos, size;
		CalcBounds(matDraw, w, h, pos, size);
		const auto margin = Vector2i(2, 2); // Add a small margin to the element bounds, to account for precision errors
		auto boundsStart = pos - margin;
		auto boundsEnd = pos + size + margin;
		auto scissorEnd = scissorOffset + scissorSize;
		if(boundsEnd.x < scissorOffset.x || boundsEnd.y < scissorOffset.y || boundsStart.x > scissorEnd.x || boundsStart.y > scissorEnd.y)
			return; // Outside of scissor rect; Skip rendering
	}

	auto &context = WGUI::GetInstance().GetContext();
	uint32_t stencilLevel = testStencilLevel;
	auto newStencilLevel = stencilLevel;
	std::array<uint32_t, 4> oldScissor;
	if(IsStencilEnabled() || useStencilGlobal) {
		drawState.GetScissor(oldScissor[0], oldScissor[1], oldScissor[2], oldScissor[3]);
		drawState.SetScissor(0u, 0u, drawInfo.size.x, drawInfo.size.y);
		++newStencilLevel;
	}
	auto useStencil = (newStencilLevel > stencilLevel);
	auto fullyTransparent = IsFullyTransparent();
	if(useStencil || !fullyTransparent)
		Render(drawInfo, drawState, matDraw, scale, stencilLevel, useStencil ? StencilPipeline::Increment : StencilPipeline::Test);

	rootPose = GetTranslationPose(origin, w, h, rootPose);
	if(m_rotationMatrix)
		rootPose = rootPose * *m_rotationMatrix;

	for(unsigned int i = 0; i < m_children.size(); i++) {
		WIBase *child = m_children[i].get();
		if(child != nullptr && child->IsSelfVisible()) {
			auto useScissorChild = (useScissor && child->GetShouldScissor()) ? true : false;
			Vector2i posScissor(scissorOffset.x, scissorOffset.y);
			Vector2i szScissor(scissorSize.x, scissorSize.y);
			Vector2i posScissorEnd(posScissor[0] + szScissor[0], posScissor[1] + szScissor[1]);

			Vector2i offsetParentNew = offsetParent + child->GetPos() + child->GetRenderOffsetPx();
			Vector2i posChild = offsetParentNew;
			const Vector2i &szChild = child->GetSize();
			Vector2i posChildEnd = posChild + szChild;
			for(unsigned char j = 0; j < 2; j++) {
				if(posChild[j] < posScissor[j])
					posChild[j] = posScissor[j];
				if(posChildEnd[j] > posScissorEnd[j])
					posChildEnd[j] = posScissorEnd[j];
			}
			if(useScissor == false)
				drawState.SetScissor(0u, 0u, drawInfo.size.x, drawInfo.size.y);
			else if(useScissorChild == false)
				drawState.SetScissor(math::max(posScissor[0], 0), math::max(posScissor[1], 0), math::max(szScissor[0], 0), math::max(szScissor[1], 0)); // Use parent scissor values

			posScissor = posChild;
			szScissor = posChildEnd - posChild;

			//auto yScissor = context.GetHeight() -(posScissor[1] +szScissor[1]); // Move origin to top left (OpenGL)
			//drawCmd->SetScissor(posScissor[0],yScissor,szScissor[0],szScissor[1]);
			if(useScissor == true && useScissorChild == true)
				drawState.SetScissor(math::max(posScissor[0], 0), math::max(posScissor[1], 0), math::max(szScissor[0], 0), math::max(szScissor[1], 0));

			float aOriginal = drawState.renderAlpha;
			if(child->ShouldIgnoreParentAlpha())
				drawState.renderAlpha = 1.f;
			else {
				float alpha = GetAlpha();
				drawState.renderAlpha = aOriginal * alpha;
				if(drawState.renderAlpha > 1.f)
					drawState.renderAlpha = 1.f;
				else if(drawState.renderAlpha < 0.f)
					drawState.renderAlpha = 0.f;
			}
			auto childDrawInfo = drawInfo;
			childDrawInfo.offset = child->m_pos;
			childDrawInfo.transform = rootPose;
			math::set_flag(childDrawInfo.flags, DrawInfo::Flags::UseScissor, useScissorChild);
			math::set_flag(childDrawInfo.flags, DrawInfo::Flags::UseStencil, useStencilGlobal);
			math::set_flag(childDrawInfo.flags, DrawInfo::Flags::DontSkipIfOutOfBounds, dontSkipIfOutOfBounds);
			auto scaleChild = scale * child->GetScale();
			child->Draw(childDrawInfo, drawState, offsetParentNew, posScissor, szScissor, scaleChild, newStencilLevel);
			drawState.renderAlpha = aOriginal;
		}
	}
	if(useStencil) // Undo stencil
	{
		// Reset scissor
		drawState.SetScissor(oldScissor[0], oldScissor[1], oldScissor[2], oldScissor[3]);
		Render(drawInfo, drawState, matDraw, scale, newStencilLevel, StencilPipeline::Decrement);
	}
}
void pragma::gui::types::WIBase::Draw(const DrawInfo &drawInfo, DrawState &drawState)
{
	auto scissorPos = GetPos();
	auto scissorSize = drawInfo.size;
	if(math::is_flag_set(drawInfo.flags, DrawInfo::Flags::UseScissor)) {
		scissorPos = {};
		scissorSize = GetSize();
	}
	drawState.SetScissor(scissorPos.x, scissorPos.y, scissorSize.x, scissorSize.y);
	Draw(drawInfo, drawState, GetPos(), scissorPos, scissorSize, GetScale());
}
void pragma::gui::types::WIBase::Draw(int w, int h, std::shared_ptr<prosper::ICommandBuffer> &cmdBuf)
{
	if(!IsVisible())
		return;
	DrawInfo drawInfo {cmdBuf};
	drawInfo.offset = GetPos();
	math::set_flag(drawInfo.flags, DrawInfo::Flags::UseScissor, GetShouldScissor());
	drawInfo.size = {w, h};
	DrawState drawState {};
	Draw(drawInfo, drawState);
}
std::string pragma::gui::types::WIBase::GetDebugInfo() const { return ""; }

void pragma::gui::types::WIBase::SetTooltip(const string::Utf8StringArg &msg) { WGUI::GetInstance().GetTooltipManager().Set(*this, msg); }
void pragma::gui::types::WIBase::SetTooltip(const LocalizedString &str) { WGUI::GetInstance().GetTooltipManager().Set(*this, str); }
std::optional<pragma::string::Utf8String> pragma::gui::types::WIBase::GetTooltip() const { return WGUI::GetInstance().GetTooltipManager().Get(*this); }
bool pragma::gui::types::WIBase::HasTooltip() const { return WGUI::GetInstance().GetTooltipManager().Contains(*this); }

pragma::gui::WIAttachment *pragma::gui::types::WIBase::AddAttachment(const std::string &name, const Vector2 &position)
{
	auto lname = name;
	string::to_lower(lname);
	auto it = m_attachments.find(lname);
	if(it == m_attachments.end())
		it = m_attachments.insert(std::make_pair(lname, std::make_shared<WIAttachment>(*this))).first;
	it->second->SetRelativePosition(position);
	return it->second.get();
}
const pragma::gui::WIAttachment *pragma::gui::types::WIBase::GetAttachment(const std::string &name) const { return const_cast<WIBase *>(this)->GetAttachment(name); }
pragma::gui::WIAttachment *pragma::gui::types::WIBase::GetAttachment(const std::string &name)
{
	auto lname = name;
	string::to_lower(lname);
	auto it = m_attachments.find(lname);
	if(it == m_attachments.end())
		return nullptr;
	return it->second.get();
}
void pragma::gui::types::WIBase::SetAttachmentPos(const std::string &name, const Vector2 &position)
{
	auto *pAttachment = GetAttachment(name);
	if(pAttachment == nullptr)
		return;
	pAttachment->SetRelativePosition(position);
}
const Vector2 *pragma::gui::types::WIBase::GetAttachmentPos(const std::string &name) const
{
	auto *pAttachment = GetAttachment(name);
	if(pAttachment == nullptr)
		return nullptr;
	return &pAttachment->GetRelativePosition();
}
const Vector2i *pragma::gui::types::WIBase::GetAbsoluteAttachmentPos(const std::string &name) const
{
	auto *pAttachment = GetAttachment(name);
	if(pAttachment == nullptr)
		return nullptr;
	return &pAttachment->GetAbsPosProperty()->GetValue();
}
const pragma::util::PVector2iProperty *pragma::gui::types::WIBase::GetAttachmentPosProperty(const std::string &name) const
{
	auto *pAttachment = GetAttachment(name);
	if(pAttachment == nullptr)
		return nullptr;
	return &pAttachment->GetAbsPosProperty();
}
void pragma::gui::types::WIBase::SetAutoSizeToContents(bool x, bool y, bool updateImmediately)
{
	math::set_flag(m_stateFlags, StateFlags::AutoSizeToContentsX, x);
	math::set_flag(m_stateFlags, StateFlags::AutoSizeToContentsY, y);
	if(updateImmediately && (x || y))
		UpdateAutoSizeToContents();
}
void pragma::gui::types::WIBase::SetAutoSizeToContents(bool autoSize) { SetAutoSizeToContents(autoSize, autoSize); }
bool pragma::gui::types::WIBase::ShouldAutoSizeToContentsX() const { return math::is_flag_set(m_stateFlags, StateFlags::AutoSizeToContentsX); }
bool pragma::gui::types::WIBase::ShouldAutoSizeToContentsY() const { return math::is_flag_set(m_stateFlags, StateFlags::AutoSizeToContentsY); }
bool pragma::gui::types::WIBase::Wrap(WIBase &wrapper)
{
	auto *parent = GetParent();
	if(parent == nullptr)
		return false;
	auto pos = GetPos();
	auto size = GetSize();
	float left, top, right, bottom;
	auto hasAnchor = GetAnchor(left, top, right, bottom);
	ClearAnchor();
	SetParent(&wrapper);
	SetPos(0, 0);

	wrapper.SetParent(parent);
	wrapper.SetPos(pos);
	wrapper.SetSize(size);
	if(hasAnchor)
		wrapper.SetAnchor(left, top, right, bottom);

	SetAnchor(0.f, 0.f, 1.f, 1.f);
	return true;
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::Wrap(const std::string &wrapperClass)
{
	auto *parent = GetParent();
	if(parent == nullptr)
		return nullptr; // Can't wrap root element
	auto *wrapper = WGUI::GetInstance().Create(wrapperClass);
	if(wrapper == nullptr)
		return nullptr;
	Wrap(*wrapper);
	return wrapper;
}
bool pragma::gui::types::WIBase::HasAnchor() const { return m_anchor.has_value(); }
void pragma::gui::types::WIBase::SetAnchorOffset(Anchor::Edge edge, float offset)
{
	if(!m_anchor)
		return;
	switch(edge) {
	case Anchor::Edge::Left:
		m_anchor->pxOffsetLeft = offset;
		break;
	case Anchor::Edge::Right:
		m_anchor->pxOffsetRight = offset;
		break;
	case Anchor::Edge::Top:
		m_anchor->pxOffsetTop = offset;
		break;
	case Anchor::Edge::Bottom:
		m_anchor->pxOffsetBottom = offset;
		break;
	case Anchor::Edge::HorizontalCenter:
		m_anchor->pxOffsetHorizontalCenter = offset;
		break;
	case Anchor::Edge::VerticalCenter:
		m_anchor->pxOffsetVerticalCenter = offset;
		break;
	}
}
std::pair<Vector2, Vector2> pragma::gui::types::WIBase::GetAnchorBounds(uint32_t refWidth, uint32_t refHeight) const
{
	auto anchorMin = Vector2 {m_anchor->left * refWidth, m_anchor->top * refHeight};
	auto anchorMax = Vector2 {m_anchor->right * refWidth, m_anchor->bottom * refHeight};
	return {anchorMin, anchorMax};
}
std::pair<Vector2, Vector2> pragma::gui::types::WIBase::GetAnchorBounds() const
{
	auto *pParent = GetParent();
	auto w = pParent ? pParent->GetWidth() : GetWidth();
	auto h = pParent ? pParent->GetHeight() : GetHeight();
	return GetAnchorBounds(w, h);
}
void pragma::gui::types::WIBase::ClearAnchor() { m_anchor = {}; }
void pragma::gui::types::WIBase::AnchorWithMargin(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom)
{
	ClearAnchor();
	SetPos(left, top);
	auto *p = GetParent();
	if(!p)
		return;
	SetSize(p->GetWidth() - (right + left), p->GetHeight() - (top + bottom));
	SetAnchor(0.f, 0.f, 1.f, 1.f);
}
void pragma::gui::types::WIBase::AnchorWithMargin(uint32_t margin) { AnchorWithMargin(margin, margin, margin, margin); }
void pragma::gui::types::WIBase::SetAnchorEdgeEnabled(Anchor::Edge edge, bool enabled)
{
	if(!m_anchor)
		return;
	m_anchor->SetEdgeEnabled(edge, enabled);
}
bool pragma::gui::types::WIBase::IsAnchorEdgeEnabled(Anchor::Edge edge) const
{
	if(!m_anchor)
		return false;
	return m_anchor->IsEdgeEnabled(edge);
}
bool pragma::gui::types::WIBase::HasHorizontalAnchor() const { return IsAnchorEdgeEnabled(Anchor::Edge::Left) || IsAnchorEdgeEnabled(Anchor::Edge::Right) || IsAnchorEdgeEnabled(Anchor::Edge::HorizontalCenter); }
bool pragma::gui::types::WIBase::HasVerticalAnchor() const { return IsAnchorEdgeEnabled(Anchor::Edge::Top) || IsAnchorEdgeEnabled(Anchor::Edge::Bottom) || IsAnchorEdgeEnabled(Anchor::Edge::VerticalCenter); }
bool pragma::gui::types::WIBase::IsStretchedByAnchorX() const
{
	// If left and right anchor are defined, then the element's width is defined by the parent.
	// The only exception is if the left and right anchor values are the same, in which case
	// the anchor only defines the element's x position and has no effect on its width.
	if(IsAnchorEdgeEnabled(Anchor::Edge::Left) && IsAnchorEdgeEnabled(Anchor::Edge::Right)) {
		if(math::abs(m_anchor->right - m_anchor->left) < 0.001f)
			return false;
		return true;
	}
	return false;
}
bool pragma::gui::types::WIBase::IsStretchedByAnchorY() const
{
	// If top and bottom anchor are defined, then the element's height is defined by the parent.
	// The only exception is if the top and bottom anchor values are the same, in which case
	// the anchor only defines the element's y position and has no effect on its height.
	if(IsAnchorEdgeEnabled(Anchor::Edge::Top) && IsAnchorEdgeEnabled(Anchor::Edge::Bottom)) {
		if(math::abs(m_anchor->bottom - m_anchor->top) < 0.001f)
			return false;
		return true;
	}
	return false;
}
void pragma::gui::types::WIBase::InitializeAnchor(Anchor::EdgeFlags edges)
{
	if(!m_anchor.has_value())
		return;
	UpdateAnchorOffsets(edges);
	UpdateAnchorTransform();
}
void pragma::gui::types::WIBase::SetAnchor(float left, float top, float right, float bottom, uint32_t refWidth, uint32_t refHeight)
{
	m_anchor = Anchor {};
	m_anchor->left = left;
	m_anchor->right = right;
	m_anchor->top = top;
	m_anchor->bottom = bottom;
	m_anchor->SetEdgeEnabled(Anchor::Edge::Left);
	m_anchor->SetEdgeEnabled(Anchor::Edge::Right);
	m_anchor->SetEdgeEnabled(Anchor::Edge::Top);
	m_anchor->SetEdgeEnabled(Anchor::Edge::Bottom);

	InitializeAnchor(Anchor::EdgeFlags::Left | Anchor::EdgeFlags::Right | Anchor::EdgeFlags::Top | Anchor::EdgeFlags::Bottom);
}
void pragma::gui::types::WIBase::SetAnchorHorizontal(float left, float right)
{
	if(!m_anchor.has_value())
		m_anchor = Anchor {};
	m_anchor->left = left;
	m_anchor->right = right;

	// Disable conflicting axes
	m_anchor->SetEdgeEnabled(Anchor::Edge::HorizontalCenter, false);

	m_anchor->SetEdgeEnabled(Anchor::Edge::Left);
	m_anchor->SetEdgeEnabled(Anchor::Edge::Right);

	InitializeAnchor(Anchor::EdgeFlags::Left | Anchor::EdgeFlags::Right);
}
void pragma::gui::types::WIBase::SetAnchorVertical(float top, float bottom)
{
	if(!m_anchor.has_value())
		m_anchor = Anchor {};
	m_anchor->top = top;
	m_anchor->bottom = bottom;

	// Disable conflicting axes
	m_anchor->SetEdgeEnabled(Anchor::Edge::VerticalCenter, false);

	m_anchor->SetEdgeEnabled(Anchor::Edge::Top);
	m_anchor->SetEdgeEnabled(Anchor::Edge::Bottom);

	InitializeAnchor(Anchor::EdgeFlags::Top | Anchor::EdgeFlags::Bottom);
}
void pragma::gui::types::WIBase::SetAnchorCenter(int32_t offsetX, int32_t offsetY)
{
	SetAnchorHorizontalCenter(offsetX);
	SetAnchorVerticalCenter(offsetY);
}
void pragma::gui::types::WIBase::SetAnchorHorizontalCenter(int32_t offset)
{
	if(!m_anchor.has_value())
		m_anchor = Anchor {};
	// Disable conflicting axes
	m_anchor->SetEdgeEnabled(Anchor::Edge::Left, false);
	m_anchor->SetEdgeEnabled(Anchor::Edge::Right, false);
	m_anchor->SetEdgeEnabled(Anchor::Edge::HorizontalCenter);
	m_anchor->left = 0.5f;
	m_anchor->right = 0.5f;
	m_anchor->pxOffsetHorizontalCenter = offset;

	InitializeAnchor(Anchor::EdgeFlags::HorizontalCenter);
}
void pragma::gui::types::WIBase::SetAnchorVerticalCenter(int32_t offset)
{
	if(!m_anchor.has_value())
		m_anchor = Anchor {};
	// Disable conflicting axes
	m_anchor->SetEdgeEnabled(Anchor::Edge::Top, false);
	m_anchor->SetEdgeEnabled(Anchor::Edge::Bottom, false);
	m_anchor->SetEdgeEnabled(Anchor::Edge::VerticalCenter);
	m_anchor->top = 0.5f;
	m_anchor->bottom = 0.5f;
	m_anchor->pxOffsetVerticalCenter = offset;

	InitializeAnchor(Anchor::EdgeFlags::VerticalCenter);
}
void pragma::gui::types::WIBase::UpdateAnchorOffsets(Anchor::EdgeFlags edges)
{
	if(m_anchor.has_value() == false)
		return;
	auto anchorBounds = GetAnchorBounds(m_parent ? m_parent->GetWidth() : GetWidth(), m_parent ? m_parent->GetHeight() : GetHeight());
	auto &pos = GetPos();
	if(math::is_flag_set(edges, Anchor::EdgeFlags::Left))
		m_anchor->pxOffsetLeft = pos.x - anchorBounds.first.x;
	if(math::is_flag_set(edges, Anchor::EdgeFlags::Top))
		m_anchor->pxOffsetTop = pos.y - anchorBounds.first.y;
	if(math::is_flag_set(edges, Anchor::EdgeFlags::Right))
		m_anchor->pxOffsetRight = pos.x + GetWidth() - anchorBounds.second.x;
	if(math::is_flag_set(edges, Anchor::EdgeFlags::Bottom))
		m_anchor->pxOffsetBottom = pos.y + GetHeight() - anchorBounds.second.y;
}
void pragma::gui::types::WIBase::SetAnchor(float left, float top, float right, float bottom)
{
	auto *pParent = GetParent();
	auto w = pParent ? pParent->GetWidth() : GetWidth();
	auto h = pParent ? pParent->GetHeight() : GetHeight();
	SetAnchor(left, top, right, bottom, w, h);
}
void pragma::gui::types::WIBase::SetAnchor(Anchor::Edge edge, float f)
{
	if(m_anchor.has_value() == false)
		m_anchor = Anchor {};
	switch(edge) {
	case Anchor::Edge::Left:
		m_anchor->left = f;
		break;
	case Anchor::Edge::Right:
		m_anchor->right = f;
		break;
	case Anchor::Edge::Top:
		m_anchor->top = f;
		break;
	case Anchor::Edge::Bottom:
		m_anchor->bottom = f;
		break;
	}
}
bool pragma::gui::types::WIBase::GetAnchor(float &outLeft, float &outTop, float &outRight, float &outBottom) const
{
	if(m_anchor.has_value() == false) {
		outLeft = 0.f;
		outRight = 0.f;
		outTop = 0.f;
		outBottom = 0.f;
		return false;
	}
	outLeft = m_anchor->left;
	outRight = m_anchor->right;
	outTop = m_anchor->top;
	outBottom = m_anchor->bottom;
	return true;
}
bool pragma::gui::types::WIBase::GetAnchorPixelOffsets(float &outLeft, float &outTop, float &outRight, float &outBottom) const
{
	if(m_anchor.has_value() == false) {
		outLeft = 0.f;
		outRight = 0.f;
		outTop = 0.f;
		outBottom = 0.f;
		return false;
	}
	outLeft = m_anchor->pxOffsetLeft;
	outRight = m_anchor->pxOffsetRight;
	outTop = m_anchor->pxOffsetTop;
	outBottom = m_anchor->pxOffsetBottom;
	return true;
}
void pragma::gui::types::WIBase::UpdateAnchorTransform(bool positionOnly)
{
	auto *pParent = GetParent();
	if(pParent == nullptr || m_anchor.has_value() == false)
		return;
	auto anchorBounds = GetAnchorBounds();

	auto curPos = GetPos();
	auto curSize = GetSize();
	auto elMin = Vector2 {curPos.x, curPos.y};
	auto elMax = Vector2 {curPos.x + curSize.x, curPos.y + curSize.y};

	if(m_anchor->IsEdgeEnabled(Anchor::Edge::Left) && m_anchor->IsEdgeEnabled(Anchor::Edge::Right)) {
		elMin.x = anchorBounds.first.x + m_anchor->pxOffsetLeft;
		elMax.x = anchorBounds.second.x + m_anchor->pxOffsetRight;
	}
	else if(m_anchor->IsEdgeEnabled(Anchor::Edge::Left)) {
		elMin.x = anchorBounds.first.x + m_anchor->pxOffsetLeft;
		elMax.x = elMin.x + curSize.x;
	}
	else if(m_anchor->IsEdgeEnabled(Anchor::Edge::Right)) {
		elMax.x = anchorBounds.second.x + m_anchor->pxOffsetRight;
		elMin.x = elMax.x - curSize.x;
	}
	else if(m_anchor->IsEdgeEnabled(Anchor::Edge::HorizontalCenter)) {
		float anchorCenterX = (anchorBounds.first.x + anchorBounds.second.x) / 2.0f;
		elMin.x = anchorCenterX + m_anchor->pxOffsetHorizontalCenter - (curSize.x / 2.0f);
		elMax.x = elMin.x + curSize.x;
	}

	if(m_anchor->IsEdgeEnabled(Anchor::Edge::Top) && m_anchor->IsEdgeEnabled(Anchor::Edge::Bottom)) {
		elMin.y = anchorBounds.first.y + m_anchor->pxOffsetTop;
		elMax.y = anchorBounds.second.y + m_anchor->pxOffsetBottom;
	}
	else if(m_anchor->IsEdgeEnabled(Anchor::Edge::Top)) {
		elMin.y = anchorBounds.first.y + m_anchor->pxOffsetTop;
		elMax.y = elMin.y + curSize.y;
	}
	else if(m_anchor->IsEdgeEnabled(Anchor::Edge::Bottom)) {
		elMax.y = anchorBounds.second.y + m_anchor->pxOffsetBottom;
		elMin.y = elMax.y - curSize.y;
	}
	else if(m_anchor->IsEdgeEnabled(Anchor::Edge::VerticalCenter)) {
		float anchorCenterY = (anchorBounds.first.y + anchorBounds.second.y) / 2.0f;
		elMin.y = anchorCenterY + m_anchor->pxOffsetVerticalCenter - (curSize.y / 2.0f);
		elMax.y = elMin.y + curSize.y;
	}

	auto sz = elMax - elMin;
	if(!positionOnly)
		ApplySize(sz);
	ApplyPos(elMin);
}
void pragma::gui::types::WIBase::Remove()
{
	if(math::is_flag_set(m_stateFlags, StateFlags::IsBeingRemoved))
		return;
	math::set_flag(m_stateFlags, StateFlags::IsBeingRemoved);
	CallCallbacks<void>("OnPreRemove");
	for(auto &hChild : *GetChildren()) {
		if(hChild.IsValid() == false)
			continue;
		if(math::is_flag_set(hChild->m_stateFlags, StateFlags::DontRemoveOnParentRemoval)) {
			hChild->ClearParent();
			continue;
		}
		hChild->Remove();
	}
	auto hThis = GetHandle();
	OnRemove();
	if(!hThis.IsValid())
		return;
	if(m_parent)
		m_parent->OnChildDeleted(*this);
	CallCallbacks<void>("OnRemove");
	if(!hThis.IsValid())
		return;
	WGUI::GetInstance().Remove(*this);
}
void pragma::gui::types::WIBase::OnRemove() {}
void pragma::gui::types::WIBase::UpdateThink()
{
	auto &wgui = WGUI::GetInstance();
	auto it = wgui.m_thinkingElements.end();
	if(math::is_flag_set(m_stateFlags, StateFlags::IsInThinkingList))
		it = std::find_if(wgui.m_thinkingElements.begin(), wgui.m_thinkingElements.end(), [this](WIHandle &hEl) { return hEl.get() == this; });

	if(ShouldThink()) {
		if(it != wgui.m_thinkingElements.end())
			return;
		wgui.m_thinkingElements.push_back(GetHandle());
		wgui.m_thinkingElementsDirty = true;
		m_stateFlags |= StateFlags::IsInThinkingList;
		return;
	}
	if(it == wgui.m_thinkingElements.end())
		return;
	wgui.m_thinkingElements.erase(it);
	m_stateFlags &= ~StateFlags::IsInThinkingList;
}
bool pragma::gui::types::WIBase::ShouldThink() const
{
	auto shouldThink = (math::is_flag_set(m_stateFlags, StateFlags::ThinkingEnabled | StateFlags::MouseCheckEnabledBit) || m_fade != nullptr || math::is_flag_set(m_stateFlags, StateFlags::SkinAppliedBit) == false);
	if(shouldThink == false)
		return false;
	if(IsSelfVisible() == false)
		return m_fade != nullptr || math::is_flag_set(m_stateFlags, StateFlags::UpdateIfInvisibleBit | StateFlags::ParentUpdateIfInvisibleBit | StateFlags::RenderIfZeroAlpha);
	return IsParentVisible() || math::is_flag_set(m_stateFlags, StateFlags::ParentUpdateIfInvisibleBit);
}
void pragma::gui::types::WIBase::EnableThinking() { SetThinkingEnabled(true); }
void pragma::gui::types::WIBase::DisableThinking() { SetThinkingEnabled(false); }
void pragma::gui::types::WIBase::SetThinkingEnabled(bool enabled)
{
	math::set_flag(m_stateFlags, StateFlags::ThinkingEnabled, enabled);
	UpdateThink();
}
uint64_t pragma::gui::types::WIBase::GetIndex() const { return m_index; }
void pragma::gui::types::WIBase::SetIndex(uint64_t idx) { m_index = idx; }
void pragma::gui::types::WIBase::SetParent(WIBase *base, std::optional<uint32_t> childIndex)
{
	std::function<void(WIBase *, WIBase *)> updateDepth = nullptr;
	updateDepth = [&updateDepth](WIBase *el, WIBase *base) {
		auto curDepth = el->m_depth;
		el->m_depth = base ? (base->m_depth + 1) : ((el == WGUI::GetInstance().GetBaseElement()) ? 0 : 1);
		if(el->m_depth == curDepth)
			return;
		if(math::is_flag_set(el->m_stateFlags, StateFlags::UpdateScheduledBit))
			WGUI::GetInstance().ScheduleElementForUpdate(*el, true);
		for(auto &hChild : *el->GetChildren()) {
			if(hChild.expired())
				continue;
			updateDepth(hChild.get(), el);
		}
	};
	updateDepth(this, base);
	if(base == this || (m_parent.get() == base)) {
		if(childIndex.has_value() == false)
			return;
		auto curChildIndex = m_parent->FindChildIndex(*this);
		if(curChildIndex.has_value() && *curChildIndex == *childIndex)
			return;
	}
	if(base != nullptr && base->GetParent() == this)
		base->ClearParent();
	ClearParent();
	if(base == nullptr) {
		m_parent = WIHandle();
		UpdateParentAlignment();
		UpdateVisibility();
		UpdateParentThink();
		return;
	}

	m_parent = base->GetHandle();
	base->AddChild(this, childIndex, false);

	UpdateParentAlignment();
	UpdateVisibility();
	UpdateParentThink();
	base->UpdateAutoSizeToContents();
}
pragma::gui::types::WIBase *pragma::gui::types::WIBase::GetParent() const
{
	if(!m_parent.IsValid())
		return nullptr;
	return m_parent.get();
}
void pragma::gui::types::WIBase::ClearParent()
{
	if(!m_parent.IsValid())
		return;
	WIBase *p = m_parent.get();
	m_parent = WIHandle();
	if(p == nullptr)
		return;
	p->RemoveChild(this);
	p->UpdateAutoSizeToContents();
}
void pragma::gui::types::WIBase::RemoveChild(WIBase *child)
{
	for(int i = static_cast<int>(m_children.size()) - 1; i >= 0; i--) {
		WIHandle &hnd = m_children[i];
		if(hnd.get() == child) {
			child->ClearParent();
			m_children.erase(m_children.begin() + i);
			OnChildRemoved(child);
		}
	}
}
void pragma::gui::types::WIBase::AddChild(WIBase *child, std::optional<uint32_t> childIndex, bool enableCheck)
{
	if(child == this)
		return;
	if(enableCheck) {
		auto curIndex = FindChildIndex(*child);
		if(curIndex.has_value()) {
			if(childIndex.has_value() == false || *curIndex == *childIndex)
				return;
			child->ClearParent();
		}
	}
	if(child->HasChild(this))
		child->RemoveChild(this);
	InsertGUIElement(m_children, child->GetHandle(), childIndex);
	child->SetParent(this);
	OnChildAdded(child);
}
void pragma::gui::types::WIBase::AddChild(WIBase *child, std::optional<uint32_t> childIndex) { AddChild(child, childIndex, true); }
bool pragma::gui::types::WIBase::HasChild(WIBase *child)
{
	for(unsigned int i = 0; i < m_children.size(); i++) {
		if(m_children[i].get() == child)
			return true;
	}
	return false;
}
std::optional<uint32_t> pragma::gui::types::WIBase::FindChildIndex(WIBase &child) const
{
	auto it = std::find_if(m_children.begin(), m_children.end(), [&child](const WIHandle &hEl) -> bool { return hEl.get() == &child; });
	if(it == m_children.end())
		return {};
	return it - m_children.begin();
}
void pragma::gui::types::WIBase::OnChildAdded(WIBase *child) { CallCallbacks<void, WIBase *>("OnChildAdded", child); }
void pragma::gui::types::WIBase::OnChildRemoved(WIBase *child) { CallCallbacks<void, WIBase *>("OnChildRemoved", child); }
bool pragma::gui::types::WIBase::PosInBounds(int x, int y) const { return PosInBounds(Vector2i(x, y)); }
bool pragma::gui::types::WIBase::PosInBounds(const Vector2i &pos) const
{
	Vector2 tmp {pos};
	AbsolutePosToRelative(tmp);
	return DoPosInBounds(tmp);
}
bool pragma::gui::types::WIBase::DoPosInBounds(const Vector2 &pos) const
{
	Vector2i startPos, size;
	GetVisibleBounds(startPos, size);
	startPos -= GetPos();
	auto endPos = startPos + size;
	return pos.x >= startPos.x && pos.x < endPos.x && pos.y >= startPos.y && pos.y < endPos.y;
}
void pragma::gui::types::WIBase::Resize() { SetSize(GetSize()); }
const pragma::util::PBoolProperty &pragma::gui::types::WIBase::GetMouseInBoundsProperty() const { return m_bMouseInBounds; }
bool pragma::gui::types::WIBase::MouseInBounds() const
{
	auto *el = GetBaseRootElement();
	auto cursorPos = el ? el->GetCursorPos() : Vector2 {};
	return PosInBounds(static_cast<int>(cursorPos.x), static_cast<int>(cursorPos.y));
}
bool pragma::gui::types::WIBase::GetMouseInputEnabled() const { return math::is_flag_set(m_stateFlags, StateFlags::AcceptMouseInputBit); }
bool pragma::gui::types::WIBase::GetKeyboardInputEnabled() const { return math::is_flag_set(m_stateFlags, StateFlags::AcceptKeyboardInputBit); }
bool pragma::gui::types::WIBase::GetScrollInputEnabled() const { return math::is_flag_set(m_stateFlags, StateFlags::AcceptScrollInputBit); }
bool pragma::gui::types::WIBase::GetFileDropInputEnabled() const { return math::is_flag_set(m_stateFlags, StateFlags::FileDropInputEnabled); }
void pragma::gui::types::WIBase::AbsolutePosToRelative(Vector2 &pos) const
{
	pos = glm::inverse(GetAbsolutePose()) * Vector4 {pos * 2.f, 0.f, 1.f};
	pos /= 2.f;
}
void pragma::gui::types::WIBase::UpdateMouseInBounds(const Vector2 &relPos, bool forceFalse)
{
	bool old = *m_bMouseInBounds;
	auto newInBounds = false;
	if(!forceFalse)
		newInBounds = DoPosInBounds(relPos);
	*m_bMouseInBounds = newInBounds;
	if(old == *m_bMouseInBounds)
		return;
	SetElementState(ElementStateFlags::Hover, *m_bMouseInBounds);
	if(!math::is_flag_set(m_stateFlags, StateFlags::AcceptMouseInputBit))
		return;
	if(*m_bMouseInBounds == true)
		OnCursorEntered();
	else
		OnCursorExited();
}
void pragma::gui::types::WIBase::UpdateMouseInBounds(bool forceFalse)
{
	auto &context = WGUI::GetInstance().GetContext();
	auto *el = GetBaseRootElement();
	auto cursorPos = el ? el->GetCursorPos() : Vector2 {};
	AbsolutePosToRelative(cursorPos);
	return UpdateMouseInBounds(cursorPos, forceFalse);
}
void pragma::gui::types::WIBase::DoUpdateChildrenMouseInBounds(const Mat4 &parentPose, const Vector2 &cursorPos, bool ignoreVisibility, bool forceFalse)
{
	if(ignoreVisibility == false && IsVisible() == false)
		return;
	auto localPose = parentPose * GetRelativePose(0.f, 0.f);
	auto relCursorPos = glm::inverse(localPose) * Vector4 {cursorPos * 2.f, 0.f, 1.f};
	auto wasInBounds = **m_bMouseInBounds;
	UpdateMouseInBounds(Vector2 {relCursorPos} / 2.f, forceFalse);
	if(*m_bMouseInBounds == wasInBounds && *m_bMouseInBounds == false)
		return;
	if(*m_bMouseInBounds == false)
		forceFalse = true;
	for(unsigned int i = 0; i < m_children.size(); i++) {
		WIHandle &hChild = m_children[i];
		if(is_valid(hChild) && (hChild->IsVisible() || hChild->ShouldThinkIfInvisible()))
			hChild->DoUpdateChildrenMouseInBounds(parentPose * GetRelativePose(hChild->GetX(), hChild->GetY()), cursorPos, ignoreVisibility, forceFalse);
	}
}
void pragma::gui::types::WIBase::UpdateChildrenMouseInBounds(bool ignoreVisibility, bool forceFalse)
{
	auto &context = WGUI::GetInstance().GetContext();
	auto *el = GetBaseRootElement();
	auto cursorPos = el ? el->GetCursorPos() : Vector2 {};
	DoUpdateChildrenMouseInBounds(GetAbsolutePose(), cursorPos, ignoreVisibility, forceFalse);
}
pragma::util::EventReply pragma::gui::types::WIBase::OnFilesDropped(const std::vector<std::string> &files) { return util::EventReply::Unhandled; }
bool pragma::gui::types::WIBase::IsFileHovering() const { return math::is_flag_set(m_stateFlags, StateFlags::FileDropHover); }
void pragma::gui::types::WIBase::SetFileHovering(bool hover)
{
	if(hover) {
		math::set_flag(m_stateFlags, StateFlags::FileDropHover);
		auto *elRoot = GetBaseRootElement();
		if(elRoot)
			elRoot->SetFileHoverElement(*this, true);
		OnFileDragEntered();
		return;
	}
	if(!math::is_flag_set(m_stateFlags, StateFlags::FileDropHover))
		return;
	math::set_flag(m_stateFlags, StateFlags::FileDropHover, false);
	auto *elRoot = GetBaseRootElement();
	if(elRoot)
		elRoot->SetFileHoverElement(*this, false);
	OnFileDragExited();
}
void pragma::gui::types::WIBase::OnFileDragEntered() { CallCallbacks<void>("OnFileDragEntered"); }
void pragma::gui::types::WIBase::OnFileDragExited() { CallCallbacks<void>("OnFileDragExited"); }
void pragma::gui::types::WIBase::OnCursorEntered()
{
	if(math::is_flag_set(m_stateFlags, StateFlags::FileDropInputEnabled)) {
		auto *elRoot = GetBaseRootElement();
		if(elRoot && elRoot->IsMainFileHovering())
			SetFileHovering(true);
	}
	CallCallbacks<void>("OnCursorEntered");
}
void pragma::gui::types::WIBase::OnCursorExited()
{
	if(math::is_flag_set(m_stateFlags, StateFlags::FileDropHover))
		SetFileHovering(false);
	CallCallbacks<void>("OnCursorExited");
}
void pragma::gui::types::WIBase::SetMouseInputEnabled(bool b)
{
	math::set_flag(m_stateFlags, StateFlags::AcceptMouseInputBit, b);
	if(b == false && *m_bMouseInBounds == true) {
		OnCursorExited();
		*m_bMouseInBounds = false;
	}
}
void pragma::gui::types::WIBase::SetKeyboardInputEnabled(bool b) { math::set_flag(m_stateFlags, StateFlags::AcceptKeyboardInputBit, b); }
void pragma::gui::types::WIBase::SetScrollInputEnabled(bool b) { math::set_flag(m_stateFlags, StateFlags::AcceptScrollInputBit, b); }
void pragma::gui::types::WIBase::SetFileDropInputEnabled(bool b)
{
	math::set_flag(m_stateFlags, StateFlags::FileDropInputEnabled, b);
	if(b)
		SetMouseMovementCheckEnabled(true);
}
pragma::util::EventReply pragma::gui::types::WIBase::MouseCallback(platform::MouseButton button, platform::KeyState state, platform::Modifier mods)
{
	auto hThis = GetHandle();

	if(button == platform::MouseButton::Left && state == platform::KeyState::Press) {
		ChronoTimePoint now = util::Clock::now();
		auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_clickStart);
		if(duration.count() <= 300) {
			math::set_flag(m_stateFlags, StateFlags::ClickedBit, false);
			if(OnDoubleClick() == util::EventReply::Handled)
				return util::EventReply::Handled;
		}
		else {
			math::set_flag(m_stateFlags, StateFlags::ClickedBit, true);
			m_clickStart = util::Clock::now();
		}
	}

	auto reply = util::EventReply::Unhandled;
	CallCallbacksWithOptionalReturn<util::EventReply, platform::MouseButton, platform::KeyState, platform::Modifier>("OnMouseEvent", reply, button, state, mods);
	if(reply == util::EventReply::Handled)
		return util::EventReply::Handled;
	if(!hThis.IsValid())
		return util::EventReply::Unhandled;
	if(button == platform::MouseButton::Left) {
		if(state == platform::KeyState::Press) {
			auto reply = util::EventReply::Unhandled;
			CallCallbacksWithOptionalReturn<util::EventReply>("OnMousePressed", reply);
			if(!hThis.IsValid())
				return util::EventReply::Unhandled;
			if(reply == util::EventReply::Unhandled)
				return OnMousePressed();
			return reply;
		}
		else if(state == platform::KeyState::Release) {
			auto reply = util::EventReply::Unhandled;
			CallCallbacksWithOptionalReturn<util::EventReply>("OnMouseReleased", reply);
			if(!hThis.IsValid())
				return util::EventReply::Unhandled;
			if(reply == util::EventReply::Unhandled)
				return OnMouseReleased();
			return reply;
		}
	}
	//std::cout<<"MouseCallback: "<<button<<","<<action<<std::endl;
	return util::EventReply::Unhandled;
}
pragma::util::EventReply pragma::gui::types::WIBase::OnMousePressed() { return util::EventReply::Unhandled; }
pragma::util::EventReply pragma::gui::types::WIBase::OnMouseReleased() { return util::EventReply::Unhandled; }
pragma::util::EventReply pragma::gui::types::WIBase::OnDoubleClick()
{
	auto reply = util::EventReply::Unhandled;
	CallCallbacksWithOptionalReturn<util::EventReply>("OnDoubleClick", reply);
	return reply;
}
pragma::util::EventReply pragma::gui::types::WIBase::JoystickCallback(const platform::Joystick &joystick, uint32_t key, platform::KeyState state)
{
	auto reply = util::EventReply::Unhandled;
	CallCallbacksWithOptionalReturn<util::EventReply, std::reference_wrapper<const platform::Joystick>, uint32_t, platform::KeyState>("OnJoystickEvent", reply, std::ref(joystick), key, state);
	return reply;
}
pragma::util::EventReply pragma::gui::types::WIBase::KeyboardCallback(platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods)
{
	//std::cout<<"KeyboardCallback: "<<key<<","<<action<<std::endl;
	auto reply = util::EventReply::Unhandled;
	CallCallbacksWithOptionalReturn<util::EventReply, platform::Key, int, platform::KeyState, platform::Modifier>("OnKeyEvent", reply, key, scanCode, state, mods);
	return reply;
}
pragma::util::EventReply pragma::gui::types::WIBase::CharCallback(unsigned int c, platform::Modifier mods)
{
	//std::cout<<"CharCallback: "<<char(c)<<","<<action<<std::endl;
	auto reply = util::EventReply::Unhandled;
	CallCallbacksWithOptionalReturn<util::EventReply, int, platform::Modifier>("OnCharEvent", reply, c, mods);
	return reply;
}
pragma::util::EventReply pragma::gui::types::WIBase::ScrollCallback(Vector2 offset, bool offsetAsPixels)
{
	//std::cout<<"ScrollCallback: "<<xoffset<<","<<yoffset<<std::endl;
	auto reply = util::EventReply::Unhandled;
	CallCallbacksWithOptionalReturn<util::EventReply, Vector2, bool>("OnScroll", reply, offset, offsetAsPixels);
	return reply;
}

pragma::gui::types::WIBase *pragma::gui::types::WIBase::FindDeepestChild(const std::function<bool(const WIBase &)> &predInspect, const std::function<bool(const WIBase &)> &predValidCandidate)
{
	auto largestZPos = std::numeric_limits<int32_t>::lowest();
	WIBase *r = nullptr;
	if(predValidCandidate(*this))
		r = this;
	for(auto &hChild : m_children) {
		if(hChild.IsValid() == false)
			continue;
		if(predInspect(*hChild.get()) == true && hChild.get()->GetZPos() > largestZPos) {
			auto *rChild = hChild->FindDeepestChild(predInspect, predValidCandidate);
			if(rChild) {
				r = rChild;
				largestZPos = hChild->GetZPos();
			}
		}
	}
	return r;
}
void pragma::gui::types::WIBase::InjectMouseMoveInput(int32_t x, int32_t y)
{
	OnCursorMoved(x, y);
	UpdateChildrenMouseInBounds(false);
}
pragma::util::EventReply pragma::gui::types::WIBase::InjectMouseInput(platform::MouseButton button, platform::KeyState state, platform::Modifier mods)
{
	auto *el = FindDeepestChild([](const WIBase &el) { return el.IsSelfVisible() && el.MouseInBounds(); }, [](const WIBase &el) { return el.GetMouseInputEnabled() && el.IsSelfVisible(); });
	if(el == nullptr)
		return util::EventReply::Handled;
	return InjectMouseButtonCallback(*el, button, state, mods);
}
pragma::util::EventReply pragma::gui::types::WIBase::InjectKeyboardInput(platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods) { return KeyboardCallback(key, scanCode, state, mods); }
pragma::util::EventReply pragma::gui::types::WIBase::InjectCharInput(unsigned int c, platform::Modifier mods) { return CharCallback(c, mods); }
pragma::util::EventReply pragma::gui::types::WIBase::InjectScrollInput(Vector2 offset, bool offsetAsPixels)
{
	auto *el = FindDeepestChild([](const WIBase &el) { return el.IsSelfVisible() && el.MouseInBounds(); }, [](const WIBase &el) { return el.GetScrollInputEnabled() && el.IsSelfVisible(); });
	if(el != nullptr)
		return el->ScrollCallback(offset, offsetAsPixels);
	return util::EventReply::Unhandled;
}

std::vector<pragma::util::GString> &pragma::gui::types::WIBase::GetStyleClasses() { return m_styleClasses; }
void pragma::gui::types::WIBase::AddStyleClass(std::string_view className)
{
	if(HasStyleClass(className))
		return;
	std::string lclassName {className};
	string::to_lower(lclassName);
	m_styleClasses.push_back(util::register_global_string(lclassName));
}
void pragma::gui::types::WIBase::RemoveStyleClass(std::string_view className)
{
	auto it = FindStyleClass(className);
	if(it == m_styleClasses.end())
		return;
	m_styleClasses.erase(it);
}
std::vector<pragma::util::GString>::iterator pragma::gui::types::WIBase::FindStyleClass(std::string_view className)
{
	return std::find_if(m_styleClasses.begin(), m_styleClasses.end(), [&className](const util::GString &styleClass) { return string::compare(className, static_cast<std::string_view>(styleClass), false); });
}
std::vector<pragma::util::GString>::const_iterator pragma::gui::types::WIBase::FindStyleClass(std::string_view className) const { return const_cast<WIBase *>(this)->FindStyleClass(className); }
bool pragma::gui::types::WIBase::HasStyleClass(std::string_view className) const { return FindStyleClass(className) != m_styleClasses.end(); }
void pragma::gui::types::WIBase::ClearStyleClasses() { m_styleClasses.clear(); }

void pragma::gui::types::WIBase::SetStyledStatesMask(ElementStateFlags mask) { m_styledStatesMask = mask; }
pragma::gui::ElementStateFlags pragma::gui::types::WIBase::GetStyledStatesMask() const { return m_styledStatesMask; }
bool pragma::gui::types::WIBase::HasStyleForState(ElementStateFlags state) const { return math::is_flag_set(m_styledStatesMask, state); }

/////////////////

static std::unordered_map<pragma::platform::MouseButton, pragma::gui::WIHandle> __lastMouseGUIElements;
pragma::util::EventReply pragma::gui::types::WIBase::InjectMouseButtonCallback(WIBase &el, platform::MouseButton button, platform::KeyState state, platform::Modifier mods)
{
	auto hEl = el.GetHandle();

	auto &wgui = WGUI::GetInstance();
	auto *window = el.GetRootWindow();
	WIBase *pFocused = wgui.GetFocusedElement(window);
	auto c = wgui.GetFocusCount(window);
	auto hFocused = pFocused ? pFocused->GetHandle() : WIHandle {};
	__lastMouseGUIElements[button] = el.GetHandle();
	auto result = el.MouseCallback(button, state, mods);
	{
		auto it = __lastMouseGUIElements.find(button);
		if(hEl.IsValid() == false || it == __lastMouseGUIElements.end() || it->second.get() != &el)
			return result; // Mouse button press was hijacked by another element
	}
	// Callback may have invoked mouse button release-event already, so we have to check if our element's still there
	auto it = std::find_if(__lastMouseGUIElements.begin(), __lastMouseGUIElements.end(), [&el](const std::pair<platform::MouseButton, WIHandle> &p) { return (p.second.get() == &el) ? true : false; });
	if(it != __lastMouseGUIElements.end() && (!is_valid(it->second) || state == platform::KeyState::Release))
		__lastMouseGUIElements.erase(it);

	if(wgui.GetFocusCount() != c)
		; // Focus was already changed by callback
	else {
		if(is_valid(hFocused) && is_valid(hEl) && &el != pFocused && !pFocused->MouseInBounds()) {
			pFocused->KillFocus(); // Make sure to kill the focus AFTER the mouse callback.
			if(is_valid(hEl))
				el.RequestFocus();
		}
	}
	return result;
}
bool pragma::gui::types::WIBase::__wiMouseButtonCallback(prosper::Window &window, platform::MouseButton button, platform::KeyState state, platform::Modifier mods)
{
	if(!WGUI::IsOpen())
		return false;
	auto i = __lastMouseGUIElements.find(button);
	if(i != __lastMouseGUIElements.end()) {
		auto hEl = i->second;
		__lastMouseGUIElements.erase(i);
		if(is_valid(hEl) && hEl->IsVisible() && hEl->GetMouseInputEnabled()) {
			hEl->MouseCallback(button, platform::KeyState::Release, mods);

			if(WGUI::GetInstance().m_mouseButtonCallback && hEl.IsValid())
				WGUI::GetInstance().m_mouseButtonCallback(*hEl.get(), button, platform::KeyState::Release, mods);
		}
	}
	if(state == platform::KeyState::Press) {
		auto *pContextMenu = WIContextMenu::GetActiveContextMenu();
		if(pContextMenu && pContextMenu->IsCursorInMenuBounds() == false)
			WIContextMenu::CloseContextMenu();

		auto cursorPos = window->GetCursorPos();
		WIBase *p = WGUI::GetInstance().GetFocusedElement(&window);
		WIBase *gui = (p == nullptr || !p->IsFocusTrapped()) ? WGUI::GetInstance().GetBaseElement(&window) : p;
		auto hP = p ? p->GetHandle() : WIHandle {};
		auto hGui = gui->GetHandle();
		if(is_valid(hGui) && gui->IsVisible()) {
			gui = WGUI::GetInstance().GetGUIElement(
			  gui, static_cast<int>(cursorPos.x), static_cast<int>(cursorPos.y),
			  [&hGui, &hP, p, button, state, mods](WIBase *elChild) -> bool {
				  if(elChild->GetMouseInputEnabled() == false)
					  return false;
				  hGui = elChild->GetHandle();
				  auto result = InjectMouseButtonCallback(*elChild, button, state, mods);
				  if(result == util::EventReply::Handled) {
					  if(WGUI::GetInstance().m_mouseButtonCallback && hGui.IsValid())
						  WGUI::GetInstance().m_mouseButtonCallback(*hGui.get(), button, state, mods);
					  return true;
				  }
				  return false;
			  },
			  &window);
			if(gui)
				return true;
		}
	}
	return false;
}

static std::unordered_map<pragma::platform::Key, pragma::gui::WIHandle> __lastKeyboardGUIElements;
bool pragma::gui::types::WIBase::__wiJoystickCallback(prosper::Window &window, const platform::Joystick &joystick, uint32_t key, platform::KeyState state)
{
	if(!WGUI::IsOpen())
		return false;
	// TODO
	return false;
}
bool pragma::gui::types::WIBase::__wiKeyCallback(prosper::Window &window, platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods)
{
	if(!WGUI::IsOpen())
		return false;
	auto it = __lastKeyboardGUIElements.find(key);
	if(it != __lastKeyboardGUIElements.end()) {
		if(is_valid(it->second) && it->second->GetKeyboardInputEnabled())
			it->second->KeyboardCallback(key, scanCode, platform::KeyState::Release, mods);
		__lastKeyboardGUIElements.erase(it);
	}
	if(state == platform::KeyState::Press || state == platform::KeyState::Repeat) {
		for(auto &hEl : WGUI::GetInstance().GetBaseElements()) {
			if(hEl.expired())
				continue;
			auto *elRoot = const_cast<WIRoot *>(static_cast<const WIRoot *>(hEl.get()));
			auto *gui = elRoot->GetFocusedElement();
			while(gui) {
				if(key == platform::Key::Escape && !gui->IsFocusTrapped()) {
					gui->KillFocus();
					break;
				}
				else if(gui->GetKeyboardInputEnabled()) {
					auto itCur = std::find_if(__lastKeyboardGUIElements.begin(), __lastKeyboardGUIElements.end(), [key](const std::pair<platform::Key, WIHandle> &p) { return (p.first == key) ? true : false; });
					WIHandle hCur {};
					if(itCur != __lastKeyboardGUIElements.end())
						hCur = itCur->second;
					__lastKeyboardGUIElements[key] = gui->GetHandle();
					auto hGui = gui->GetHandle();
					auto result = gui->KeyboardCallback(key, scanCode, state, mods);

					// Callback may have invoked key release-event already, so we have to check if our element's still there
					auto it = std::find_if(__lastKeyboardGUIElements.begin(), __lastKeyboardGUIElements.end(), [gui, key](const std::pair<platform::Key, WIHandle> &p) { return (p.first == key && p.second.get() == gui) ? true : false; });
					if(it != __lastKeyboardGUIElements.end()) {
						if(!is_valid(it->second) || state == platform::KeyState::Release)
							__lastKeyboardGUIElements.erase(it); // Key is already released
					}

					if(state != platform::KeyState::Release && result == util::EventReply::Unhandled && hCur.IsValid()) {
						// The "gui" element chose not to handle the keyboard event, so we'll restore the previous reference.
						// Effectively this means:
						// - Whichever element handled the "Press" event, gets to handle the "Release" event.
						// - If no element handled the "Press" event, it's first-come-first-serve
						__lastKeyboardGUIElements[key] = hCur;
					}

					if(result == util::EventReply::Handled) {
						if(WGUI::GetInstance().m_keyboardCallback && hGui.IsValid())
							WGUI::GetInstance().m_keyboardCallback(*hGui.get(), key, scanCode, state, mods);
						return true;
					}
				}

				gui = gui->GetParent();
			}
		}
	}
	return false;
}

bool pragma::gui::types::WIBase::__wiCharCallback(prosper::Window &window, unsigned int c)
{
	if(!WGUI::IsOpen())
		return false;
	for(auto &hEl : WGUI::GetInstance().GetBaseElements()) {
		if(hEl.expired())
			continue;
		auto *elRoot = const_cast<WIRoot *>(static_cast<const WIRoot *>(hEl.get()));
		auto *gui = elRoot->GetFocusedElement();
		if(gui) {
			if(gui->GetKeyboardInputEnabled()) {
				auto hGui = gui->GetHandle();
				auto res = gui->CharCallback(c);
				if(res == util::EventReply::Handled) {
					if(WGUI::GetInstance().m_charCallback && hGui.IsValid())
						WGUI::GetInstance().m_charCallback(*hGui.get(), c);
					return true;
				}
			}
		}
	}
	return false;
}

bool pragma::gui::types::WIBase::__wiScrollCallback(prosper::Window &window, Vector2 offset)
{
	if(!WGUI::IsOpen())
		return false;
	auto cursorPos = window->GetCursorPos();
	WIBase *gui = WGUI::GetInstance().GetBaseElement(&window);
	if(gui->IsVisible()) {
		gui = WGUI::GetInstance().GetGUIElement(gui, static_cast<int>(cursorPos.x), static_cast<int>(cursorPos.y), [](WIBase *elChild) -> bool { return elChild->GetScrollInputEnabled(); }, &window);
		while(gui != nullptr) {
			auto hGui = gui->GetHandle();
			if(gui->GetScrollInputEnabled() && gui->ScrollCallback(offset) == util::EventReply::Handled) {
				if(WGUI::GetInstance().m_scrollCallback && hGui.IsValid())
					WGUI::GetInstance().m_scrollCallback(*hGui.get(), offset);
				return true;
			}
			if(!hGui.IsValid())
				return false;
			gui = gui->GetParent();
		}
	}
	return false;
}

bool pragma::gui::types::WIBase::__wiFileDragEnterCallback(prosper::Window &window)
{
	if(!WGUI::IsOpen())
		return false;
	auto *el = WGUI::GetInstance().GetBaseElement(&window);
	if(!el)
		return false;
	el->SetMainFileHovering(true);
	return true;
}
bool pragma::gui::types::WIBase::__wiFileDragExitCallback(prosper::Window &window)
{
	if(!WGUI::IsOpen())
		return false;
	auto *el = WGUI::GetInstance().GetBaseElement(&window);
	if(!el)
		return false;
	el->SetMainFileHovering(false);
	return true;
}
bool pragma::gui::types::WIBase::__wiFileDropCallback(prosper::Window &window, const std::vector<std::string> &files)
{
	if(!WGUI::IsOpen())
		return false;
	auto *el = WGUI::GetInstance().GetBaseElement(&window);
	if(!el)
		return false;
	el->DropFiles(files);
	return true;
}

void pragma::gui::types::WIBase::FadeIn(float tFade, float alphaTarget)
{
	m_fade = std::make_unique<WIFadeInfo>(tFade);
	m_fade->alphaTarget = alphaTarget;
	UpdateThink();
}
void pragma::gui::types::WIBase::FadeOut(float tFade, bool removeOnFaded)
{
	m_fade = std::make_unique<WIFadeInfo>(tFade);
	m_fade->alphaTarget = 0.f;
	m_fade->removeOnFaded = removeOnFaded;
	UpdateThink();
}
bool pragma::gui::types::WIBase::IsFading() const { return (m_fade != nullptr) ? true : false; }
bool pragma::gui::types::WIBase::IsFadingIn() const
{
	if(!IsFading())
		return false;
	return (m_fade->alphaTarget >= GetAlpha()) ? true : false;
}
bool pragma::gui::types::WIBase::IsFadingOut() const
{
	if(!IsFading())
		return false;
	return (m_fade->alphaTarget < GetAlpha()) ? true : false;
}
void pragma::gui::types::WIBase::SetIgnoreParentAlpha(bool ignoreParentAlpha) { math::set_flag(m_stateFlags, StateFlags::IgnoreParentAlpha, ignoreParentAlpha); }
bool pragma::gui::types::WIBase::ShouldIgnoreParentAlpha() const { return math::is_flag_set(m_stateFlags, StateFlags::IgnoreParentAlpha); }

std::ostream &pragma::gui::types::operator<<(std::ostream &stream, WIBase &el)
{
	el.Print(stream);
	return stream;
}
