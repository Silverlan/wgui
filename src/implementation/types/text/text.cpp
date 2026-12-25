// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module pragma.gui;

import :types.text;

decltype(pragma::gui::types::WIText::s_textBuffer) pragma::gui::types::WIText::s_textBuffer = nullptr;
pragma::gui::types::WIText::WIText() : WIBase(), m_font(nullptr), m_breakHeight(0), m_wTexture(0), m_hTexture(0), m_autoBreak(AutoBreak::NONE), m_renderTarget(nullptr)
{
	SetColor(Color(0, 0, 0, 255));
	SetAutoSizeToText(true);

	m_text = string::FormattedText::Create();
	string::FormattedText::Callbacks callbacks {};
	const auto fShiftBufferLines = [this](string::LineIndex lineIndex, int32_t shiftOffset) {
		for(auto i = lineIndex; i < m_lineInfos.size(); ++i) {
			auto &lineInfo = m_lineInfos.at(i);
			auto numBuffers = lineInfo.GetBufferCount();
			for(auto i = decltype(numBuffers) {0u}; i < numBuffers; ++i)
				lineInfo.GetBufferInfo(i)->absLineIndex += shiftOffset;
		}
	};
	callbacks.onLineAdded = [this, fShiftBufferLines](string::FormattedTextLine &line) {
		auto lineIdx = line.GetIndex();
		auto &lineInfo = *m_lineInfos.insert(m_lineInfos.begin() + lineIdx, LineInfo {});
		lineInfo.wpLine = line.shared_from_this();
		ScheduleRenderUpdate();
		PerformTextPostProcessing();

		fShiftBufferLines(lineIdx + 1, 1);
	};
	callbacks.onLineRemoved = [this, fShiftBufferLines](string::FormattedTextLine &line) {
		auto lineIdx = line.GetIndex();
		m_lineInfos.erase(m_lineInfos.begin() + lineIdx);
		SetFlag(Flags::ApplySubTextTags);
		PerformTextPostProcessing();

		fShiftBufferLines(lineIdx, -1);
	};
	callbacks.onLineChanged = [this](string::FormattedTextLine &line) {
		m_lineInfos.at(line.GetIndex()).bufferUpdateRequired = true;
		ScheduleRenderUpdate();
		PerformTextPostProcessing();
	};
	callbacks.onTextCleared = [this]() {
		m_lineInfos.clear();
		PerformTextPostProcessing();
	};
	callbacks.onTagAdded = [this](string::TextTag &tag) {
		if(tag.IsValid() == false)
			return;
		auto &openingTag = *tag.GetOpeningTagComponent();
		auto &tagName = openingTag.GetTagName();
		std::shared_ptr<WITextDecorator> pDecorator = nullptr;
		if(tagName == "color" || tagName == "c")
			pDecorator = AddDecorator<WITextTagColor>(tag);
		else if(tagName == "link" || tagName == "l")
			pDecorator = AddDecorator<WITextTagLink>(tag);
		else if(tagName == "underline" || tagName == "u")
			pDecorator = AddDecorator<WITextTagUnderline>(tag);
		else if(tagName == "tooltip" || tagName == "t")
			pDecorator = AddDecorator<WITextTagTooltip>(tag);
		else if(tagName == "template") {
			// TODO: Not yet implemented!
			// Allow insertion of custom tags after the fact
		}

		auto &label = openingTag.GetLabel();
		if(pDecorator == nullptr || label.empty())
			return;
		auto itLabel = m_labelToDecorators.find(label);
		if(itLabel == m_labelToDecorators.end())
			itLabel = m_labelToDecorators.insert(std::make_pair<std::string, std::vector<std::weak_ptr<WITextTag>>>(std::string {label}, {})).first;
		itLabel->second.push_back(std::static_pointer_cast<WITextTag>(pDecorator));
	};
	callbacks.onTagRemoved = [this](string::TextTag &tag) {
		auto it = std::find_if(m_tagInfos.begin(), m_tagInfos.end(), [&tag](const std::shared_ptr<WITextDecorator> &tagOther) { return tagOther->IsTag() && &static_cast<WITextTag &>(*tagOther).GetTag() == &tag; });
		if(it != m_tagInfos.end())
			m_tagInfos.erase(it);

		auto *pOpeningTagComponent = tag.GetOpeningTagComponent();
		if(pOpeningTagComponent == nullptr)
			return;

		auto &label = pOpeningTagComponent->GetLabel();
		if(label.empty())
			return;
		auto itLabel = m_labelToDecorators.find(label);
		if(itLabel == m_labelToDecorators.end())
			return;
		auto itTag = std::find_if(itLabel->second.begin(), itLabel->second.end(), [&tag](const std::weak_ptr<WITextTag> &wpTag) {
			if(wpTag.expired())
				return false;
			auto pTag = wpTag.lock();
			return pTag->IsValid() && &pTag->GetTag() == &tag;
		});
		if(itTag == itLabel->second.end())
			return;
		itLabel->second.erase(itTag);
	};
	callbacks.onTagsCleared = [this]() { m_tagInfos.clear(); };
	m_text->SetCallbacks(callbacks);
	SetTagsEnabled(false);

	auto &shaderManager = WGUI::GetInstance().GetContext().GetShaderManager();
	m_shader = shaderManager.GetShader("wguitext");

	RegisterCallback<void, std::reference_wrapper<const string::Utf8String>>("OnTextChanged");
	RegisterCallback<void, const FontInfo *>("OnFontChanged");
	RegisterCallback<void, std::reference_wrapper<const std::shared_ptr<prosper::RenderTarget>>>("OnTextRendered");
	RegisterCallback<void>("OnContentsChanged");
	RegisterCallbackWithOptionalReturn<util::EventReply, std::string>("HandleLinkTagAction");
}

pragma::gui::types::WIText::~WIText()
{
	auto &context = WGUI::GetInstance().GetContext();
	context.KeepResourceAliveUntilPresentationComplete(m_renderTarget);
	context.KeepResourceAliveUntilPresentationComplete(m_shadowRenderTarget);
	context.KeepResourceAliveUntilPresentationComplete(m_shadowBlurSet);

	DestroyShadow();
	DestroyBlur();
}

void pragma::gui::types::WIText::SetAutoSizeToText(bool bAutoSize) { SetAutoSizeToContents(bAutoSize); }
bool pragma::gui::types::WIText::ShouldAutoSizeToText() const { return ShouldAutoSizeToContentsX() || ShouldAutoSizeToContentsY(); }
void pragma::gui::types::WIText::UpdateTags() { SetFlag(Flags::ApplySubTextTags); }

std::string pragma::gui::types::WIText::GetDebugInfo() const { return "Text: " + GetText().cpp_str(); }

std::pair<Vector2i, Vector2i> pragma::gui::types::WIText::GetCharacterPixelBounds(string::LineIndex lineIdx, string::CharOffset charOffset) const
{
	if(lineIdx >= m_lineInfos.size())
		return {{0, 0}, {0, 0}};
	auto &lineInfo = m_lineInfos.at(lineIdx);
	auto &line = *m_text->GetLine(lineIdx);
	auto &strLine = line.GetFormattedLine().GetText();
	if(strLine.empty())
		return {{0, 0}, {0, 0}};
	if(charOffset >= strLine.size())
		charOffset = strLine.size() - 1;
	auto strViewLine = string::Utf8StringView {strLine};

	std::string strHidden;
	if(IsTextHidden()) {
		strHidden = std::string(strViewLine.length(), '*');
		strViewLine = strHidden;
	}

	auto subLineIndex = lineInfo.subLineIndexOffset;
	string::CharOffset offset = 0;
	string::CharOffset lineStartOffset = 0;
	for(auto numChars : lineInfo.subLines) {
		auto endOffset = offset + numChars;
		if(charOffset >= endOffset) {
			++subLineIndex;
			lineStartOffset = endOffset;
		}
		else
			break;
		offset = endOffset;
	}

	Vector2i startOffset {};
	startOffset.y = subLineIndex * GetLineHeight();
	FontManager::GetTextSize(strViewLine.substr(lineStartOffset, charOffset - lineStartOffset), 0u, GetFont(), &startOffset.x);

	auto endOffset = startOffset;
	endOffset.y += GetLineHeight();
	FontManager::GetTextSize(strViewLine.at(charOffset), charOffset, GetFont(), &endOffset.x);
	endOffset.x += startOffset.x;
	return {startOffset, endOffset};
}

void pragma::gui::types::WIText::Initialize()
{
	WIBase::Initialize();
	m_baseEl = CreateChild<WITextBase>();
	auto *el = static_cast<WITextBase *>(m_baseEl.get());
	if(el != nullptr) {
		el->SetZPos(10);
		el->SetTextElement(*this);
		el->SetAlignment(Alignment::Fill);
		el->GetColorProperty()->Link(*GetColorProperty());
	}

	SetText("");
	SetFont(FontManager::GetDefaultFont().get());
	InitializeTextBuffer(WGUI::GetInstance().GetContext());
}

pragma::gui::types::WITextBase *pragma::gui::types::WIText::GetBaseElement() { return static_cast<WITextBase *>(m_baseEl.get()); }

void pragma::gui::types::WIText::OnSizeChanged(const Vector2i &oldSize, ChangeSource changeSource)
{
	if(m_fitParentWidth)
		return;
	if(GetWidth() != oldSize.x && m_autoBreak != AutoBreak::NONE)
		SizeToContents(true, true, changeSource);
}

const pragma::gui::FontInfo *pragma::gui::types::WIText::GetFont() const { return m_font.get(); }
const std::vector<pragma::gui::types::WIText::LineInfo> &pragma::gui::types::WIText::GetLines() const { return const_cast<WIText *>(this)->GetLines(); }
std::vector<pragma::gui::types::WIText::LineInfo> &pragma::gui::types::WIText::GetLines() { return m_lineInfos; }
pragma::string::FormattedTextLine *pragma::gui::types::WIText::GetLine(string::LineIndex lineIdx) { return m_text->GetLine(lineIdx); }
uint32_t pragma::gui::types::WIText::GetLineCount() const { return m_text->GetLineCount(); }
uint32_t pragma::gui::types::WIText::GetTextWidth() const
{
	auto *font = GetFont();
	uint32_t width = 0;
	for(auto &lineInfo : m_lineInfos) {
		if(lineInfo.subLines.empty()) {
			int32_t wChar = 0;
			int32_t wLine = 0;
			auto line = lineInfo.wpLine.lock();
			FontManager::GetTextSize(line->Substr(0, line->GetLength()), 0, font, &wLine);
			width = std::max(static_cast<int32_t>(width), wLine);
			continue;
		}
		size_t offset = 0;
		for(auto subLineLen : lineInfo.subLines) {
			auto sub = lineInfo.wpLine.lock()->Substr(offset, subLineLen);

			int32_t wChar = 0;
			int32_t wLine = 0;
			FontManager::GetTextSize(sub, 0, font, &wLine);
			width = std::max(static_cast<int32_t>(width), wLine);

			offset += subLineLen;
		}
	}
	return width;
}
uint32_t pragma::gui::types::WIText::GetTotalLineCount() const
{
	if(m_lineInfos.empty())
		return 0;
	auto &lastLine = m_lineInfos.back();
	return lastLine.subLineIndexOffset + lastLine.GetNumLines();
}
int pragma::gui::types::WIText::GetLineHeight() const { return m_font->GetBoundingBoxHeight() + m_breakHeight; }
int pragma::gui::types::WIText::GetBreakHeight() { return m_breakHeight; }
void pragma::gui::types::WIText::SetBreakHeight(int breakHeight) { m_breakHeight = breakHeight; }
const pragma::string::FormattedText &pragma::gui::types::WIText::GetFormattedTextObject() const { return const_cast<WIText *>(this)->GetFormattedTextObject(); }
pragma::string::FormattedText &pragma::gui::types::WIText::GetFormattedTextObject() { return *m_text; }
const pragma::string::Utf8String &pragma::gui::types::WIText::GetText() const { return m_text->GetUnformattedText(); }
const pragma::string::Utf8String &pragma::gui::types::WIText::GetFormattedText() const { return m_text->GetFormattedText(); }
void pragma::gui::types::WIText::SetTabSpaceCount(uint32_t numberOfSpaces) { m_tabSpaceCount = numberOfSpaces; }
uint32_t pragma::gui::types::WIText::GetTabSpaceCount() const { return m_tabSpaceCount; }
void pragma::gui::types::WIText::SetFont(const std::string_view &font) { SetFont(FontManager::GetFont(font.data()).get()); }
void pragma::gui::types::WIText::SetFont(const FontInfo *font, bool reload)
{
	if(m_font.get() == font && !reload)
		return;
	m_font = (font != nullptr) ? font->shared_from_this() : nullptr;
	if(m_font)
		FontManager::InitializeFontGlyphs(GetText(), *m_font);
	SetDirty();

	ScheduleRenderUpdate(true);
	for(auto &lineInfo : m_lineInfos)
		lineInfo.bufferUpdateRequired = true;

	if(ShouldAutoSizeToText())
		SizeToContents(true, true, ChangeSource::Content);
	CallCallbacks<void, const FontInfo *>("OnFontChanged", font);
}
void pragma::gui::types::WIText::ReloadFont()
{
	SetFont(m_font.get(), true);
	SetText(GetText());
}

void pragma::gui::types::WIText::SetCacheEnabled(bool bEnabled)
{
	SetFlag(Flags::Cache, bEnabled);
	if(bEnabled == true || m_renderTarget == nullptr)
		return;
	WGUI::GetInstance().GetContext().KeepResourceAliveUntilPresentationComplete(m_renderTarget);
	m_renderTarget = nullptr;
}
bool pragma::gui::types::WIText::IsCacheEnabled() const { return math::is_flag_set(m_flags, Flags::Cache); }

void pragma::gui::types::WIText::ApplyStyle(Style &style)
{
	if(auto font = style.GetPropertyValue<udm::String>("font"); font) {
		auto resolvedFont = FontManager::ResolveFontAlias(*font);
		SetFont(resolvedFont);
	}
	if(auto text = style.GetPropertyValue<udm::String>("text"); text)
		SetText(*text);
	if(auto textTransform = style.GetPropertyValue<udm::String>("textTransform"); textTransform) {
		if(*textTransform == "uppercase") {
			auto text = GetText();
			text.toUpper();
			SetText(text);
		}
		else if(*textTransform == "lowercase") {
			auto text = GetText();
			text.toLower();
			SetText(text);
		}
		else if(*textTransform == "capitalize") {
			// TODO
			// LOGGER.warn("'capitalize' text transform currently not implemented!");
			/*auto text = el.GetText();
			auto capitalizeNext = true;
			for (size_t i=0;i<text.size();++i) {
				auto &c = text[i];
				if (pragma::string::WHITESPACE.find(c) != std::string::npos)
					capitalizeNext = true;
				else if (capitalizeNext)
				{
					capitalizeNext = false;
					// TODO: This is not a pretty way of handling it
					pragma::string::Utf8String cstr {c};
					cstr.toUpper();
					if (!cstr.empty())
						c = cstr.front();
				}
			}*/
		}
		else
			style.LogInvalidProperty("textTransform");
	}

	if(auto shadowOffset = style.GetArrayPropertyValues<udm::Int32>("shadowOffset"); shadowOffset) {
		if(shadowOffset->size() == 2) {
			if(auto shadowColor = style.FindProperty("shadowColor"); shadowColor) {
				auto color = shadowColor->GetColor();
				if(color)
					SetShadowColor(*color);
			}

			SetShadowOffset({(*shadowOffset)[0], (*shadowOffset)[1]});
			EnableShadow(true);
		}
		else
			style.LogInvalidProperty("shadowOffset");
	}

	if(auto wrap = style.GetPropertyValue<udm::String>("wrap"); wrap) {
		if(*wrap == "none")
			SetAutoBreakMode(AutoBreak::NONE);
		else if(*wrap == "word")
			SetAutoBreakMode(AutoBreak::WHITESPACE);
		else if(*wrap == "char")
			SetAutoBreakMode(AutoBreak::ANY);
		else
			style.LogInvalidProperty("wrap");
		SetAutoSizeToText(true);
		SetFitParentWidth(GetAutoBreakMode() != AutoBreak::NONE && !style.FindProperty("width"));
	}
	if(auto maxLines = style.GetPropertyValue<udm::Int32>("maxLines"); maxLines)
		SetMaxLineCount(*maxLines > 0 ? static_cast<uint32_t>(*maxLines) : 0u);
	if(auto overflow = style.GetPropertyValue<udm::String>("textOverflow"); overflow) {
		if(*overflow == "clip")
			SetTextOverflow(TextOverflow::Clip);
		else if(*overflow == "ellipsis")
			SetTextOverflow(TextOverflow::Ellipsis);
		else
			style.LogInvalidProperty("textOverflow");
	}
}

void pragma::gui::types::WIText::SetMaxLineCount(uint32_t count)
{
	if(count == m_maxLines)
		return;
	m_maxLines = count;
	ScheduleRenderUpdate(true);
}
void pragma::gui::types::WIText::SetTextOverflow(TextOverflow overflow)
{
	if(overflow == m_overflow)
		return;
	m_overflow = overflow;
	ScheduleRenderUpdate(true);
}
void pragma::gui::types::WIText::SetFitParentWidth(bool b)
{
	if(b == m_fitParentWidth)
		return;
	m_fitParentWidth = b;
	OnParentChanged(nullptr, GetParent());
	ScheduleRenderUpdate(true);
}
void pragma::gui::types::WIText::OnParentChanged(WIBase *oldParent, WIBase *newParent)
{
	WIBase::OnParentChanged(oldParent, newParent);
	if(m_cbParentSize.IsValid())
		m_cbParentSize.Remove();
	if(!m_fitParentWidth || !newParent)
		return;
	m_cbParentSize = newParent->AddCallback("OnSizeChanged", FunctionCallback<void>::Create([this]() {
		if(GetWrapWidth() != m_lastWrapWidth)
			ScheduleRenderUpdate();
	}));
	ScheduleRenderUpdate(true);
}
bool pragma::gui::types::WIText::IsTruncated() const
{
	for(auto &lineInfo : m_lineInfos) {
		if(lineInfo.truncated || lineInfo.hidden)
			return true;
	}
	return false;
}

// The width at which lines are broken
int32_t pragma::gui::types::WIText::GetWrapWidth() const
{
	auto max = GetMaxWidth();
	if(m_fitParentWidth) {
		auto *parent = GetParent();
		auto w = parent ? parent->GetInnerWidth() : 0;
		if(w <= 0)
			return max ? *max : std::numeric_limits<int32_t>::max();
		return max ? std::min(w, *max) : w;
	}

	auto w = max ? *max : GetWidth();
	return (w > 0 && GetWidth() > 0) ? w : 0;
}

const pragma::string::Utf8String &pragma::gui::types::WIText::GetEllipsisString() const
{
	// If there is a ("...") character in the font, we'll use that, otherwise fall back to actual three dots
	static constexpr char32_t ELLIPSIS_CODE_POINT = 0x2026;
	static constexpr char *ELLIPSIS_UTF8 = "\xE2\x80\xA6";
	static constexpr char *THREE_DOTS = "...";

	static const string::Utf8String ellipsis {ELLIPSIS_UTF8};
	static const string::Utf8String dots {THREE_DOTS};
	return (m_font && m_font->GetGlyphInfo(ELLIPSIS_CODE_POINT)) ? ellipsis : dots;
}

int pragma::gui::types::WIText::GetTextHeight()
{
	if(m_font == nullptr)
		return 0;
	auto h = m_font->GetBoundingBoxHeight();
	auto numLines = GetTotalLineCount();
	return numLines * h + (((numLines > 0) ? (numLines - 1) : 0) * m_breakHeight);
}

Vector2i pragma::gui::types::WIText::CalcTextSize() const
{
	Vector2i sz;
	const_cast<WIText *>(this)->GetTextSize(&sz.x, &sz.y);
	return sz;
}

void pragma::gui::types::WIText::GetTextSize(int *w, int *h, const string::Utf8StringView *inText, const FontInfo *pfont)
{
	auto *font = pfont;
	if(!font)
		font = m_font.get();
	if(font == nullptr) {
		*w = 0;
		*h = 0;
		return;
	}
	int wText = 0;
	if(inText == nullptr) {
		if(pfont)
			throw std::invalid_argument {"Custom font argument must not be supplied if no text argument was given!"};
		for(auto &line : m_text->GetLines()) {
			auto &formattedLine = line->GetFormattedLine();
			int w;
			FontManager::GetTextSize(formattedLine.GetText(), 0u, m_font.get(), &w);
			if(w > wText)
				wText = w;
		}
		auto lineCount = GetTotalLineCount();
		int hText = GetLineHeight(); //m_font->GetMaxGlyphSize();//m_font->GetSize();
		*w = wText;
		*h = hText * lineCount;
		return;
	}
	FontManager::GetTextSize(*inText, 0u, font, w);
	*h = m_font ? m_font->GetMaxGlyphSize() : 0;
}

void pragma::gui::types::WIText::SetFlag(Flags flag, bool enabled)
{
	math::set_flag(m_flags, flag, enabled);
	if(math::is_flag_set(m_flags, Flags::ApplySubTextTags | Flags::RenderTextScheduled | Flags::FullUpdateScheduled))
		EnableThinking();
}

void pragma::gui::types::WIText::Think(const std::shared_ptr<prosper::IPrimaryCommandBuffer> &drawCmd)
{
	WIBase::Think(drawCmd);
	UpdateRenderTexture(drawCmd);
	if(math::is_flag_set(m_flags, Flags::ApplySubTextTags | Flags::RenderTextScheduled | Flags::FullUpdateScheduled) == false)
		DisableThinking();
}

void pragma::gui::types::WIText::SetDirty() { SetFlag(Flags::TextDirty); }
bool pragma::gui::types::WIText::IsDirty() const { return math::is_flag_set(m_flags, Flags::TextDirty); }

void pragma::gui::types::WIText::SizeToContents(bool x, bool y, ChangeSource changeSource)
{
	if(m_fitParentWidth && GetAutoBreakMode() != AutoBreak::NONE) {
		ScheduleRenderUpdate();
		return;
	}
	int w, h;
	GetTextSize(&w, &h);
	w = ClampWidth(w);
	h = ClampHeight(h);
	if(w == GetWidth() && h == GetHeight())
		return;
	// If auto-break mode is enabled and no max width has been specified, we'll always stick to the width set by the user.
	// If max width *was* specified, we'll assume that it's okay to resize the element up to that width.
	if(GetAutoBreakMode() != AutoBreak::NONE && !m_maxWidth) {
		ScheduleRenderUpdate();
		//if(IsTextUpdateRequired(GetText()))
		//	UpdateSubLines();
		return;
	}
	if(IsShadowEnabled() == true) {
		auto &shadowOffset = *GetShadowOffset();
		w += shadowOffset.x;
		h += shadowOffset.y;
	}
	if(x && y)
		SetSize(w, h, changeSource);
	else if(x)
		SetWidth(w, false, changeSource);
	else if(y)
		SetHeight(h, false, changeSource);
}

pragma::gui::types::WIText::AutoBreak pragma::gui::types::WIText::GetAutoBreakMode() const { return m_autoBreak; }

void pragma::gui::types::WIText::SetAutoBreakMode(AutoBreak b)
{
	if(b == m_autoBreak)
		return;
	m_autoBreak = b;
	SetAutoSizeToText(b != AutoBreak::NONE);
	SizeToContents(true, true, ChangeSource::Content);
}

void pragma::gui::types::WIText::AppendText(const string::Utf8StringArg &text) { m_text->AppendText(text); }
bool pragma::gui::types::WIText::InsertText(const string::Utf8StringArg &text, string::LineIndex lineIdx, string::CharOffset charOffset) { return m_text->InsertText(text, lineIdx, charOffset); }
void pragma::gui::types::WIText::AppendLine(const string::Utf8StringArg &line) { m_text->AppendLine(line); }
void pragma::gui::types::WIText::PopFrontLine() { m_text->PopFrontLine(); }
void pragma::gui::types::WIText::PopBackLine() { m_text->PopBackLine(); }
void pragma::gui::types::WIText::RemoveLine(string::LineIndex lineIdx) { m_text->RemoveLine(lineIdx); }
bool pragma::gui::types::WIText::RemoveText(string::LineIndex lineIdx, string::CharOffset charOffset, string::TextLength len) { return m_text->RemoveText(lineIdx, charOffset, len); }
bool pragma::gui::types::WIText::RemoveText(string::TextOffset offset, string::TextLength len) { return m_text->RemoveText(offset, len); }
bool pragma::gui::types::WIText::MoveText(string::LineIndex lineIdx, string::CharOffset startOffset, string::TextLength len, string::LineIndex targetLineIdx, string::CharOffset targetCharOffset) { return m_text->MoveText(lineIdx, startOffset, len, targetLineIdx, targetCharOffset); }
pragma::string::Utf8StringView pragma::gui::types::WIText::Substr(string::TextOffset startOffset, string::TextLength len) const { return m_text->Substr(startOffset, len); }
void pragma::gui::types::WIText::Clear() { return m_text->Clear(); }
