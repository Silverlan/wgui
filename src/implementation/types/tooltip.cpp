// SPDX-FileCopyrightText: (c) 2026 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module pragma.gui;

import :types.tooltip;

pragma::gui::types::WITooltip::WITooltip() : WIBase() {}

void pragma::gui::types::WITooltip::Initialize()
{
	WIBase::Initialize();

	SetMouseInputEnabled(false);
	SetAutoSizeToContents(true);
	auto *contents = GetSystem().CreateHBox(this);
	contents->AddStyleClass("tooltip");
	m_hContents = contents->GetHandle();
	auto *pText = GetSystem().Create<WIText>(contents);
	pText->SetMaxWidth(400); // Break text when this width is exceeded
	pText->SetAutoBreakMode(WIText::AutoBreak::WHITESPACE);
	m_hText = pText->GetHandle();
}

void pragma::gui::types::WITooltip::SetText(const string::Utf8StringArg &text)
{
	if(!m_hText.IsValid())
		return;
	auto *pText = static_cast<WIText *>(m_hText.get());
	pText->SetText(text);
	pText->SizeToContents();
}
const pragma::string::Utf8String &pragma::gui::types::WITooltip::GetText() const
{
	if(!m_hText.IsValid()) {
		static string::Utf8String r;
		return r;
	}
	return static_cast<const WIText *>(m_hText.get())->GetText();
}
void pragma::gui::types::WITooltip::ValidateLayout()
{
	if(m_hContents.IsValid())
		m_hContents->Update();
	Update();
}
