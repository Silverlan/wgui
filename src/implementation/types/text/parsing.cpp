// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module pragma.gui;

import :types.text;

void pragma::gui::types::WIText::UpdateSubLines()
{
	if(m_autoBreak == AutoBreak::NONE)
		return;
	m_lastWrapWidth = GetWrapWidth();
	auto &lines = m_text->GetLines();
	string::ShiftOffset lineShift = 0;
	uint32_t curTagIdx = 0;
	uint32_t numLinesUsed = 0;
	for(auto i = decltype(lines.size()) {0u}; i < lines.size(); ++i) {
		std::optional<uint32_t> maxSubLines;
		if(m_maxLines > 0)
			maxSubLines = (numLinesUsed < m_maxLines) ? (m_maxLines - numLinesUsed) : 0u;
		auto changed = BreakLineByWidth(i, lineShift, maxSubLines);
		if(i < m_lineInfos.size())
			numLinesUsed += m_lineInfos.at(i).GetNumLines();
		if(changed == false)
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
bool pragma::gui::types::WIText::BreakLineByWidth(uint32_t lineIndex, string::ShiftOffset &lineShift, std::optional<uint32_t> maxSubLines)
{
	auto maxWidth = GetWrapWidth();
	if(m_autoBreak == AutoBreak::NONE || maxWidth <= 0 || lineIndex >= m_lineInfos.size() || m_lineInfos.at(lineIndex).wpLine.expired())
		return false;
	auto *font = GetFont();
	auto &lineInfo = m_lineInfos.at(lineIndex);
	auto oldNumLines = static_cast<string::ShiftOffset>(lineInfo.GetNumLines());
	auto shiftBuffers = [&lineInfo, &lineShift]() {
		for(auto i = decltype(lineInfo.GetBufferCount()) {0u}; i < lineInfo.GetBufferCount(); ++i)
			lineInfo.GetBufferInfo(i)->absLineIndex += lineShift;
	};

	// Hide lines that are below the max number of lines
	if(maxSubLines && *maxSubLines == 0) {
		auto changed = !lineInfo.hidden;
		lineInfo.hidden = true;
		lineInfo.truncated = lineInfo.ellipsis = false;
		lineInfo.subLines.clear();
		lineInfo.width = 0;
		if(changed)
			lineInfo.bufferUpdateRequired = true;
		lineShift -= oldNumLines;
		return changed;
	}
	auto wasHidden = lineInfo.hidden;
	lineInfo.hidden = false;

	auto line = lineInfo.wpLine.lock();
	auto &strLine = line->GetFormattedLine().GetText();
	auto strView = string::Utf8StringView {strLine};

	if(lineInfo.subLines.size() <= 1 && !lineInfo.truncated && !wasHidden) {
		int wText = 0;
		FontManager::GetTextSize(strLine, 0u, font, &wText);
		if(wText <= maxWidth) {
			lineInfo.width = wText;
			shiftBuffers();
			return false;
		}
	}

	auto oldSubLines = lineInfo.subLines;
	auto oldTruncated = lineInfo.truncated;
	auto oldEllipsis = lineInfo.ellipsis;
	auto oldVisibleLength = lineInfo.visibleLength;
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

	// Apply line limit
	lineInfo.truncated = lineInfo.ellipsis = false;
	lineInfo.visibleLength = strView.length();
	if(maxSubLines && lineInfo.subLines.size() > *maxSubLines) {
		lineInfo.subLines.resize(*maxSubLines);
		lineInfo.truncated = true;
		string::CharOffset start = 0;
		for(size_t i = 0; i + 1 < lineInfo.subLines.size(); ++i)
			start += lineInfo.subLines[i];
		auto &last = lineInfo.subLines.back();
		if(m_overflow == TextOverflow::Ellipsis) {
			// truncate with ellipsis
			int32_t wEllipsis = 0;
			FontManager::GetTextSize(GetEllipsisString(), 0u, font, &wEllipsis);
			int32_t w = 0;
			string::CharOffset keep = 0;
			while(keep < last) {
				int32_t wChar = 0;
				FontManager::GetTextSize(strView.at(start + keep), 0u, font, &wChar);
				if(w + wChar + wEllipsis > maxWidth)
					break;
				w += wChar;
				++keep;
			}
			while(keep > 0 && (strView.at(start + keep - 1) == ' ' || strView.at(start + keep - 1) == '\t'))
				--keep; // no space before the ellipsis
			lineInfo.visibleLength = start + keep;
			lineInfo.ellipsis = true;
			last = keep + static_cast<string::CharOffset>(GetEllipsisString().size()); // line includes ellipsis
		}
		else
			lineInfo.visibleLength = start + last;
	}

	// Width of the widest visible sub-line
	lineInfo.width = 0;
	string::CharOffset offset = 0;
	for(size_t i = 0; i < lineInfo.subLines.size(); ++i) {
		auto n = lineInfo.subLines[i];
		int32_t w = 0;
		if(lineInfo.ellipsis && i + 1 == lineInfo.subLines.size()) {
			auto nText = n - static_cast<string::CharOffset>(GetEllipsisString().size());
			FontManager::GetTextSize(strView.substr(offset, nText), 0u, font, &w);
			int32_t wEllipsis = 0;
			FontManager::GetTextSize(GetEllipsisString(), 0u, font, &wEllipsis);
			w += wEllipsis;
		}
		else
			FontManager::GetTextSize(strView.substr(offset, n), 0u, font, &w);
		lineInfo.width = std::max(lineInfo.width, w);
		offset += n;
	}

	auto newNumLines = static_cast<string::ShiftOffset>(lineInfo.GetNumLines());
	auto changed = wasHidden || newNumLines != oldNumLines || lineInfo.subLines != oldSubLines || lineInfo.truncated != oldTruncated || lineInfo.ellipsis != oldEllipsis || lineInfo.visibleLength != oldVisibleLength;
	if(changed)
		lineInfo.bufferUpdateRequired = true;
	else
		shiftBuffers();
	lineShift += newNumLines - oldNumLines;
	return changed;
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
			lineInfo.subLineIndexOffset = prevLine.subLineIndexOffset + prevLine.GetNumLines();
		}
	}
	AutoSizeToText();
}
void pragma::gui::types::WIText::AutoSizeToText()
{
	if(ShouldAutoSizeToText() == false)
		return;
	if(m_fitParentWidth && GetAutoBreakMode() != AutoBreak::NONE) {
		if(math::is_flag_set(m_flags, Flags::RenderTextScheduled | Flags::FullUpdateScheduled))
			return;
		int32_t w = 0;
		for(auto &lineInfo : m_lineInfos)
			w = std::max(w, lineInfo.width);
		WIBase::SetSize(w, GetTextHeight(), ChangeSource::Content);
		return;
	}
	// Calling SizeToContents here would result in infinite recursion
	int32_t w, h;
	if(GetAutoBreakMode() == AutoBreak::NONE)
		GetTextSize(&w, &h);
	else
		w = GetWidth();
	WIBase::SetSize(w, GetTextHeight(), ChangeSource::Content);
}
