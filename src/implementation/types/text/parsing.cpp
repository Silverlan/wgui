// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module pragma.gui;

import :types.text;

void pragma::gui::types::WIText::UpdateSubLines()
{
	if(m_autoBreak == AutoBreak::NONE)
		return;
	auto &lines = m_text->GetLines();
	string::ShiftOffset lineShift = 0;
	uint32_t curTagIdx = 0;
	for(auto i = decltype(lines.size()) {0u}; i < lines.size(); ++i) {
		if(BreakLineByWidth(i, lineShift) == false)
			continue;
		// Number of sub-lines have changed, we have to mark the tags associated with this line
		// as dirty
		auto &wpLine = m_lineInfos.at(i).wpLine;
		if(curTagIdx >= m_tagInfos.size() || wpLine.expired())
			continue;
		auto pLine = wpLine.lock();
		auto lineEndOffset = pLine->GetAbsEndOffset();
		m_flags |= Flags::ApplySubTextTags;
		for(auto tagIdx = curTagIdx; tagIdx < m_tagInfos.size(); ++tagIdx) {
			auto &tag = m_tagInfos.at(tagIdx);
			if(tag->GetStartTextCharOffset() > lineEndOffset) {
				curTagIdx = tagIdx;
				break;
			}
			tag->SetDirty();
		}
	}
	PerformTextPostProcessing();
	CallCallbacks<void>("OnContentsChanged");
}
bool pragma::gui::types::WIText::BreakLineByWidth(uint32_t lineIndex, string::ShiftOffset &lineShift)
{
	auto maxWidth = GetWidth();
	if(auto w = GetMaxWidth(); w)
		maxWidth = *w;
	if(m_autoBreak == AutoBreak::NONE || math::min(maxWidth, GetWidth()) == 0 || lineIndex >= m_lineInfos.size() || m_lineInfos.at(lineIndex).wpLine.expired())
		return false;
	auto *font = GetFont();
	auto &lineInfo = m_lineInfos.at(lineIndex);
	auto line = lineInfo.wpLine.lock();
	auto &strLine = line->GetFormattedLine().GetText();
	auto strView = string::Utf8StringView {strLine};
	auto len = line->GetAbsFormattedLength() - 1;
	auto i = line->GetAbsFormattedLength();
	auto breakMode = m_autoBreak;
	if(lineInfo.subLines.size() <= 1) {
		// If we previously only had one line, the chance that we have to split the line is
		// low. Perform a quick check to confirm and exit early if possible.
		int wText = 0;
		FontManager::GetTextSize(strLine, 0u, font, &wText);
		if(wText <= maxWidth) {
			// We're not updating the line buffers, so we have to change the
			// line indices of the existing buffers
			auto numBuffers = lineInfo.GetBufferCount();
			for(auto i = decltype(numBuffers) {0u}; i < numBuffers; ++i)
				lineInfo.GetBufferInfo(i)->absLineIndex += lineShift;
			return false;
		}
	}
	auto oldSubLines = lineInfo.subLines;
	auto numSubLines = lineInfo.subLines.empty() ? 1 : lineInfo.subLines.size();
	lineInfo.subLines.clear();
	const auto fBreakLine = [this, maxWidth, &strView, &lineInfo, font](string::CharOffset charOffset) -> std::optional<string::CharOffset> {
		auto startOffset = charOffset;
		int32_t wText = 0;
		auto lastSpaceCharOffset = string::LAST_CHAR;
		while(charOffset < strView.length()) {
			int32_t wChar = 0;
			auto c = strView.at(charOffset);
			FontManager::GetTextSize(c, 0u, font, &wChar);
			if(wText + wChar > maxWidth) {
				// Break
				if(charOffset == 0)
					return {}; // Don't break; Character will be out-of-bounds but there's nothing we can do
				if(GetAutoBreakMode() == AutoBreak::WHITESPACE && lastSpaceCharOffset != string::LAST_CHAR)
					charOffset = lastSpaceCharOffset + 1;
				if(charOffset == startOffset)
					++charOffset;
				auto l = charOffset - startOffset;
				lineInfo.subLines.push_back(l);
				return charOffset;
			}
			if(c == ' ' || c == '\f' || c == '\v' || c == '\t')
				lastSpaceCharOffset = charOffset;
			wText += wChar;
			++charOffset;
		}
		if(charOffset > startOffset)
			lineInfo.subLines.push_back(charOffset - startOffset);
		return {};
	};
	std::optional<string::CharOffset> startOffset = 0;
	while(startOffset.has_value())
		startOffset = fBreakLine(*startOffset);

	auto newNumSubLines = lineInfo.subLines.size();
	auto subLinesHaveChanged = newNumSubLines != numSubLines || lineInfo.subLines != oldSubLines;
	if(subLinesHaveChanged)
		lineInfo.bufferUpdateRequired = true;
	else {
		// Sublines haven't changed, no need to update the buffers.
		// The line indices have to be updated manually, however.
		auto numBuffers = lineInfo.GetBufferCount();
		for(auto i = decltype(numBuffers) {0u}; i < numBuffers; ++i)
			lineInfo.GetBufferInfo(i)->absLineIndex += lineShift;
	}

	lineShift += static_cast<string::ShiftOffset>(newNumSubLines) - static_cast<string::ShiftOffset>(numSubLines);
	return subLinesHaveChanged;
}

void pragma::gui::types::WIText::SetPrefixText(const std::string &text) { m_prefix = text; }
const std::string &pragma::gui::types::WIText::GetPrefixText() const { return m_prefix; }
void pragma::gui::types::WIText::SetSuffixText(const std::string &text) { m_suffix = text; }
const std::string &pragma::gui::types::WIText::GetSuffixText() const { return m_suffix; }

void pragma::gui::types::WIText::SetText(const LocalizedString &str)
{
	m_localeText = str;
	RefreshLocale();
}
const pragma::gui::LocalizedString &pragma::gui::types::WIText::GetLocaleText() const { return m_localeText; }
void pragma::gui::types::WIText::RefreshLocale()
{
	if(!m_localeText.IsValid())
		return;
	SetText(m_localeText.Resolve());
}

void pragma::gui::types::WIText::SetText(const string::Utf8StringArg &inText)
{
	// TranslateText may modify the text before it is applied
	string::Utf8StringArg text = *inText;
	if(!m_prefix.empty())
		text = string::Utf8String {m_prefix} + text->to_str();
	if(!m_suffix.empty())
		text = text->to_str() + string::Utf8String {m_suffix};
	CallCallbacks<void, std::reference_wrapper<string::Utf8StringArg>>("TranslateText", std::reference_wrapper<string::Utf8StringArg>(text));
	if(IsDirty() == false && *m_text == *text)
		return;
	math::set_flag(m_flags, Flags::TextDirty, false);
	math::set_flag(m_flags, Flags::ApplySubTextTags);
	ScheduleRenderUpdate(true);
	string::Utf8String oldText = *m_text;
	auto textCpy = *text;

	m_text->Clear();
	m_text->SetText(*text);

	string::Utf8String newText = *m_text;
	auto *font = GetFont();
	if(font)
		FontManager::InitializeFontGlyphs(newText, *font);
	CallCallbacks<void, std::reference_wrapper<const string::Utf8String>>("OnTextChanged", std::reference_wrapper<const string::Utf8String>(newText));
	CallCallbacks<void>("OnContentsChanged");
}
void pragma::gui::types::WIText::PerformTextPostProcessing()
{
	for(auto lineIndex = decltype(m_lineInfos.size()) {0u}; lineIndex < m_lineInfos.size(); ++lineIndex) {
		auto &lineInfo = m_lineInfos.at(lineIndex);
		if(lineIndex == 0)
			lineInfo.subLineIndexOffset = 0;
		else {
			auto &prevLine = m_lineInfos.at(lineIndex - 1);
			lineInfo.subLineIndexOffset = prevLine.subLineIndexOffset + (prevLine.subLines.empty() ? 1 : prevLine.subLines.size());
		}
	}
	AutoSizeToText();
}
void pragma::gui::types::WIText::AutoSizeToText()
{
	if(ShouldAutoSizeToText() == false)
		return;
	// Calling SizeToContents here would result in infinite recursion
	int32_t w, h;
	if(GetAutoBreakMode() == AutoBreak::NONE)
		GetTextSize(&w, &h);
	else
		w = GetWidth();
	WIBase::SetSize(w, GetTextHeight(), ChangeSource::Content);
}
