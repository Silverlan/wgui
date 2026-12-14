// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module pragma.gui;

import :types.text_entry;

import pragma.string.unicode;

pragma::gui::types::WITextEntry::WITextEntry() : WIBase()
{
	RegisterCallback<void>("OnTextEntered");
	RegisterCallback<void, std::reference_wrapper<const string::Utf8String>, bool>("OnTextChanged");
	RegisterCallback<void>("OnContentsChanged");
}

pragma::gui::types::WITextEntry::~WITextEntry() {}

void pragma::gui::types::WITextEntry::SetInputHidden(bool b)
{
	if(!m_hBase.IsValid())
		return;
	static_cast<WITextEntryBase *>(m_hBase.get())->SetInputHidden(b);
}

pragma::gui::types::WIText *pragma::gui::types::WITextEntry::GetTextElement()
{
	if(m_hBase.IsValid() == false)
		return nullptr;
	return static_cast<WITextEntryBase *>(m_hBase.get())->GetTextElement();
}

void pragma::gui::types::WITextEntry::RequestFocus()
{
	if(!m_hBase.IsValid())
		return;
	m_hBase->RequestFocus();
}

bool pragma::gui::types::WITextEntry::HasFocus()
{
	if(!m_hBase.IsValid())
		return false;
	return m_hBase->HasFocus();
}

void pragma::gui::types::WITextEntry::SetMouseInputEnabled(bool b)
{
	WIBase::SetMouseInputEnabled(b);
	if(!m_hBase.IsValid())
		return;
	m_hBase->SetMouseInputEnabled(b);
}
void pragma::gui::types::WITextEntry::SetKeyboardInputEnabled(bool b)
{
	WIBase::SetKeyboardInputEnabled(b);
	if(!m_hBase.IsValid())
		return;
	m_hBase->SetKeyboardInputEnabled(b);
}
void pragma::gui::types::WITextEntry::SizeToContents(bool x, bool y, ChangeSource changeSource)
{
	if(m_hBase.IsValid()) {
		m_hBase->SizeToContents(x, y, changeSource);
		SetSize(m_hBase->GetWidth(), m_hBase->GetHeight(), changeSource);
	}
	else
		WIBase::SizeToContents(x, y, changeSource);
}
void pragma::gui::types::WITextEntry::SetColor(float r, float g, float b, float a)
{
	WIBase::SetColor(r, g, b, a);
	m_hBase->SetColor(r, g, b, a);
}
void pragma::gui::types::WITextEntry::CreateBaseElement() { m_hBase = m_hContents->CreateChild<WITextEntryBase>(); }
void pragma::gui::types::WITextEntry::Initialize()
{
	WIBase::Initialize();

	SetMouseInputEnabled(true);
	SetKeyboardInputEnabled(true);
	SetSize(128, 25);

	AddStyleClass("text-entry");

	Vector2i size = GetSize();

	auto contents = GetSystem().CreateHBox(this);
	contents->AddStyleClass("text-entry__content-area");
	m_hContents = contents->GetHandle();

	CreateBaseElement();
	auto *pBase = static_cast<WITextEntryBase *>(m_hBase.get());
	pBase->AddStyleClass("text-entry__field");
	pBase->AddStyleClass("text-entry__field--single-line");
	pBase->SetEntryFieldElement(this);
	pBase->AddCallback("OnTextEntered",
	  FunctionCallback<>::Create(std::bind(
	    [](WIHandle hTextEntry) {
		    if(!hTextEntry.IsValid())
			    return;
		    WITextEntry *te = static_cast<WITextEntry *>(hTextEntry.get());
		    te->OnTextEntered();
	    },
	    this->GetHandle())));
	pBase->AddCallback("OnTextChanged",
	  FunctionCallback<void, std::reference_wrapper<const string::Utf8String>, bool>::Create(std::bind(
	    [](WIHandle hTextEntry, std::reference_wrapper<const string::Utf8String> text, bool changedByUser) {
		    if(!hTextEntry.IsValid())
			    return;
		    WITextEntry *te = static_cast<WITextEntry *>(hTextEntry.get());
		    te->OnTextChanged(text, changedByUser);
	    },
	    this->GetHandle(), std::placeholders::_1, std::placeholders::_2)));
	pBase->AddCallback("OnContentsChanged",
	  FunctionCallback<void>::Create(std::bind(
	    [](WIHandle hTextEntry) {
		    if(!hTextEntry.IsValid())
			    return;
		    WITextEntry *te = static_cast<WITextEntry *>(hTextEntry.get());
		    te->OnContentsChanged();
	    },
	    this->GetHandle())));
	pBase->AddCallback("OnFocusGained",
	  FunctionCallback<>::Create(std::bind(
	    [](WIHandle hTextEntry) {
		    if(!hTextEntry.IsValid())
			    return;
		    WITextEntry *te = static_cast<WITextEntry *>(hTextEntry.get());
		    te->OnFocusGained();
	    },
	    this->GetHandle())));
	pBase->AddCallback("OnFocusKilled",
	  FunctionCallback<>::Create(std::bind(
	    [](WIHandle hTextEntry) {
		    if(!hTextEntry.IsValid())
			    return;
		    WITextEntry *te = static_cast<WITextEntry *>(hTextEntry.get());
		    te->OnFocusKilled();
	    },
	    this->GetHandle())));
	pBase->SetMouseInputEnabled(GetMouseInputEnabled());
	pBase->SetKeyboardInputEnabled(GetKeyboardInputEnabled());
}

void pragma::gui::types::WITextEntry::OnTextEntered() { CallCallbacks<void>("OnTextEntered"); }

void pragma::gui::types::WITextEntry::OnTextChanged(const string::Utf8String &text, bool changedByUser) { CallCallbacks<void, std::reference_wrapper<const string::Utf8String>, bool>("OnTextChanged", text, changedByUser); }

void pragma::gui::types::WITextEntry::OnContentsChanged()
{
	if(m_hBase.IsValid()) {
		auto *pBase = static_cast<WITextEntryBase *>(m_hBase.get());
		auto *pText = pBase->GetTextElement();
		if(pText && pText->ShouldAutoSizeToText()) {
			//pBase->SizeToContents();
			if(pText->GetAutoBreakMode() != WIText::AutoBreak::NONE)
				ApplyHeight(pBase->GetHeight());
		}
	}
	CallCallbacks<void>("OnContentsChanged");
}

void pragma::gui::types::WITextEntry::OnSizeChanged(const Vector2i &oldSize, ChangeSource changeSource)
{
	auto w = GetWidth();
	auto h = GetHeight();
	if(m_hBase.IsValid()) {
		auto *pBase = static_cast<WITextEntryBase *>(m_hBase.get());
		auto *pText = pBase->GetTextElement();
		if(IsMultiLine() == false) {
			auto yBase = h;
			if(pText != nullptr) {
				auto *font = pText->GetFont();
				if(font != nullptr)
					yBase = font->GetBoundingBoxHeight();
			}
			pBase->SetHeight(yBase);
		}
	}
}

void pragma::gui::types::WITextEntry::SetMaxLength(int length)
{
	if(!m_hBase.IsValid())
		return;
	static_cast<WITextEntryBase *>(m_hBase.get())->SetMaxLength(length);
}
int pragma::gui::types::WITextEntry::GetMaxLength() const
{
	if(!m_hBase.IsValid())
		return -1;
	return static_cast<const WITextEntryBase *>(m_hBase.get())->GetMaxLength();
}

pragma::string::Utf8StringView pragma::gui::types::WITextEntry::GetText() const
{
	if(!m_hBase.IsValid())
		return {};
	return static_cast<const WITextEntryBase *>(m_hBase.get())->GetText();
}
void pragma::gui::types::WITextEntry::SetText(const string::Utf8StringArg &text)
{
	if(!m_hBase.IsValid())
		return;
	static_cast<WITextEntryBase *>(m_hBase.get())->SetText(*text);
}
void pragma::gui::types::WITextEntry::InsertText(string::Utf8StringView instext, int pos)
{
	if(!m_hBase.IsValid())
		return;
	static_cast<WITextEntryBase *>(m_hBase.get())->InsertText(instext, pos);
}
void pragma::gui::types::WITextEntry::InsertText(string::Utf8StringView text)
{
	if(!m_hBase.IsValid())
		return;
	static_cast<WITextEntryBase *>(m_hBase.get())->InsertText(text);
}
int pragma::gui::types::WITextEntry::GetCaretPos() const
{
	if(!m_hBase.IsValid())
		return 0;
	return static_cast<const WITextEntryBase *>(m_hBase.get())->GetCaretPos();
}
void pragma::gui::types::WITextEntry::SetCaretPos(int pos)
{
	if(!m_hBase.IsValid())
		return;
	static_cast<WITextEntryBase *>(m_hBase.get())->SetCaretPos(pos);
}
pragma::gui::types::WIBase *pragma::gui::types::WITextEntry::GetCaretElement() { return m_hBase.IsValid() ? static_cast<WITextEntryBase *>(m_hBase.get())->GetCaretElement() : nullptr; }
pragma::gui::types::WITextEntryBase *pragma::gui::types::WITextEntry::GetTextEntryBaseElement() { return static_cast<WITextEntryBase *>(m_hBase.get()); }
pragma::gui::types::WIBase *pragma::gui::types::WITextEntry::GetContentsElement() { return m_hContents.get(); }
bool pragma::gui::types::WITextEntry::IsNumeric() const { return false; }
bool pragma::gui::types::WITextEntry::IsMultiLine() const
{
	if(!m_hBase.IsValid())
		return false;
	return static_cast<const WITextEntryBase *>(m_hBase.get())->IsMultiLine();
}
void pragma::gui::types::WITextEntry::SetMultiLine(bool bMultiLine)
{
	if(!m_hBase.IsValid())
		return;
	static_cast<WITextEntryBase *>(m_hBase.get())->SetMultiLine(bMultiLine);

	auto *container = m_baseContainer.get();
	if(container) {
		if(bMultiLine) {
			static_cast<WITextEntryBase *>(m_hBase.get())->RemoveStyleClass("text-entry__field--single-line");
			static_cast<WITextEntryBase *>(m_hBase.get())->AddStyleClass("text-entry__field--multi-line");
		}
		else {
			static_cast<WITextEntryBase *>(m_hBase.get())->AddStyleClass("text-entry__field--single-line");
			static_cast<WITextEntryBase *>(m_hBase.get())->RemoveStyleClass("text-entry__field--multi-line");
		}
		static_cast<WITextEntryBase *>(m_hBase.get())->RefreshSkin();
	}
}
bool pragma::gui::types::WITextEntry::IsEditable() const
{
	if(!m_hBase.IsValid())
		return false;
	return static_cast<const WITextEntryBase *>(m_hBase.get())->IsEditable();
}
void pragma::gui::types::WITextEntry::SetEditable(bool bEditable)
{
	if(!m_hBase.IsValid())
		return;
	return static_cast<WITextEntryBase *>(m_hBase.get())->SetEditable(bEditable);
}
bool pragma::gui::types::WITextEntry::IsSelectable() const
{
	if(!m_hBase.IsValid())
		return false;
	return static_cast<const WITextEntryBase *>(m_hBase.get())->IsSelectable();
}
void pragma::gui::types::WITextEntry::SetSelectable(bool bSelectable)
{
	if(!m_hBase.IsValid())
		return;
	return static_cast<WITextEntryBase *>(m_hBase.get())->SetSelectable(bSelectable);
}
void pragma::gui::types::WITextEntry::GetSelectionBounds(int *start, int *end) const
{
	if(!m_hBase.IsValid()) {
		*start = 0;
		*end = 0;
		return;
	}
	return static_cast<const WITextEntryBase *>(m_hBase.get())->GetSelectionBounds(start, end);
}
void pragma::gui::types::WITextEntry::SetSelectionBounds(int start, int end)
{
	if(!m_hBase.IsValid())
		return;
	return static_cast<WITextEntryBase *>(m_hBase.get())->SetSelectionBounds(start, end);
}
void pragma::gui::types::WITextEntry::ClearSelection()
{
	if(!m_hBase.IsValid())
		return;
	return static_cast<WITextEntryBase *>(m_hBase.get())->ClearSelection();
}
void pragma::gui::types::WITextEntry::RemoveSelection()
{
	if(!m_hBase.IsValid())
		return;
	static_cast<WITextEntryBase *>(m_hBase.get())->RemoveSelectedText();
}

///////////////////////////////////

pragma::gui::types::WINumericEntry::WINumericEntry() : WITextEntry() { RegisterCallback<void, double, bool>("OnValueChanged"); }
void pragma::gui::types::WINumericEntry::CreateBaseElement() { m_hBase = m_hContents->CreateChild<WINumericEntryBase>(); }
pragma::gui::types::WINumericEntryBase *pragma::gui::types::WINumericEntry::GetNumericBase() { return static_cast<WINumericEntryBase *>(m_hBase.get()); }
const pragma::gui::types::WINumericEntryBase *pragma::gui::types::WINumericEntry::GetNumericBase() const { return const_cast<WINumericEntry *>(this)->GetNumericBase(); }
void pragma::gui::types::WINumericEntry::Initialize()
{
	WITextEntry::Initialize();

	GetNumericBase()->AddCallback("OnValueChanged", FunctionCallback<void, double, bool>::Create([hThis = GetHandle()](double v, bool byUser) mutable {
		if(!hThis.IsValid())
			return;
		static_cast<WINumericEntry *>(hThis.get())->CallCallbacks<void, double, bool>("OnValueChanged", v, byUser);
	}));

	if(!m_numeric.hUpArrow.IsValid()) {
		m_numeric.hUpArrow = CreateChild<WIArrow>();
		m_numeric.hUpArrow->SetSize(6, 6);
		m_numeric.hUpArrow->SetMouseInputEnabled(true);
		auto hThis = GetHandle();
		m_numeric.hUpArrow->AddCallback("OnMousePressed", FunctionCallback<util::EventReply>::CreateWithOptionalReturn([this, hThis](util::EventReply *reply) -> CallbackReturnType {
			*reply = util::EventReply::Handled;
			if(!hThis.IsValid())
				return CallbackReturnType::HasReturnValue;
			if(auto *b = GetNumericBase())
				b->Step(+1);
			return CallbackReturnType::HasReturnValue;
		}));
		static_cast<WIArrow *>(m_numeric.hUpArrow.get())->SetDirection(WIArrow::Direction::Up);
	}
	if(!m_numeric.hDownArrow.IsValid()) {
		m_numeric.hDownArrow = CreateChild<WIArrow>();
		m_numeric.hDownArrow->SetSize(6, 6);
		auto hThis = GetHandle();
		m_numeric.hDownArrow->AddCallback("OnMousePressed", FunctionCallback<util::EventReply>::CreateWithOptionalReturn([this, hThis](util::EventReply *reply) -> CallbackReturnType {
			*reply = util::EventReply::Handled;
			if(!hThis.IsValid())
				return CallbackReturnType::HasReturnValue;
			if(auto *b = GetNumericBase())
				b->Step(-1);
			return CallbackReturnType::HasReturnValue;
		}));
	}
	UpdateArrowPositions();
}

void pragma::gui::types::WINumericEntry::SetStepArrowsEnabled(bool enabled)
{
	if(m_numeric.hDownArrow.IsValid())
		m_numeric.hDownArrow->SetVisible(enabled);
	if(m_numeric.hUpArrow.IsValid())
		m_numeric.hUpArrow->SetVisible(enabled);
}

bool pragma::gui::types::WINumericEntry::IsNumeric() const { return true; }

std::optional<double> pragma::gui::types::WINumericEntry::GetMinValue() const { return GetConstraints().min; }
std::optional<double> pragma::gui::types::WINumericEntry::GetMaxValue() const { return GetConstraints().max; }

void pragma::gui::types::WINumericEntry::SetRange(std::optional<double> min, std::optional<double> max)
{
	if(auto *b = GetNumericBase())
		b->SetRange(min, max);
}
void pragma::gui::types::WINumericEntry::SetMinValue(std::optional<double> min)
{
	if(auto *b = GetNumericBase())
		b->SetRange(min, b->GetConstraints().max);
}
void pragma::gui::types::WINumericEntry::SetMaxValue(std::optional<double> max)
{
	if(auto *b = GetNumericBase())
		b->SetRange(b->GetConstraints().min, max);
}

double pragma::gui::types::WINumericEntry::GetValue() const { return m_hBase.IsValid() ? static_cast<const WINumericEntryBase *>(m_hBase.get())->GetValue() : 0.0; }
void pragma::gui::types::WINumericEntry::SetValue(double v)
{
	if(auto *b = GetNumericBase())
		b->SetValue(v);
}

const pragma::gui::NumericConstraints &pragma::gui::types::WINumericEntry::GetConstraints() const
{
	if(auto *b = GetNumericBase())
		return b->GetConstraints();
	throw std::runtime_error {"Invalid base element"};
	std::unreachable();
}
void pragma::gui::types::WINumericEntry::SetConstraints(const NumericConstraints &c)
{
	if(auto *b = GetNumericBase())
		b->SetConstraints(c);
}
void pragma::gui::types::WINumericEntry::SetIntegerOnly(bool b)
{
	if(auto *b = GetNumericBase())
		b->SetIntegerOnly(b);
}

void pragma::gui::types::WINumericEntry::UpdateArrowPositions()
{
	if(m_numeric.hDownArrow.IsValid() == false || m_numeric.hUpArrow.IsValid() == false)
		return;
	auto w = GetWidth();
	m_numeric.hUpArrow->SetPos(w - m_numeric.hUpArrow->GetWidth() - 4, 2);
	m_numeric.hDownArrow->SetPos(w - m_numeric.hDownArrow->GetWidth() - 4, GetHeight() - m_numeric.hDownArrow->GetHeight() - 2);
}

void pragma::gui::types::WINumericEntry::OnSizeChanged(const Vector2i &oldSize, ChangeSource changeSource)
{
	WITextEntry::OnSizeChanged(oldSize, changeSource);
	UpdateArrowPositions();
}
