// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module pragma.gui;

import :core;
import :config_skin;
import pragma.string.unicode;

#undef DrawState
#undef FindWindow

static std::unique_ptr<pragma::gui::WGUI> s_wgui = nullptr;
#ifdef WINDOWS_CLANG_COMPILER_FIX
prosper::SampleCountFlags &pragma::gui::wGUI::GET_MSAA_SAMPLE_COUNT()
{
	static prosper::SampleCountFlags v = prosper::SampleCountFlags::e1Bit;
	return v;
}
#else
prosper::SampleCountFlags pragma::gui::wGUI::MSAA_SAMPLE_COUNT = prosper::SampleCountFlags::e1Bit;
#endif
pragma::gui::WGUI &pragma::gui::WGUI::Open(prosper::IPrContext &context, const std::weak_ptr<material::MaterialManager> &wpMatManager)
{
	s_wgui = nullptr;
	s_wgui = std::make_unique<WGUI>(context, wpMatManager);
	return GetInstance();
}
void pragma::gui::WGUI::ClearWindow(const prosper::Window &window)
{
	auto it = std::find_if(m_windowRootElements.begin(), m_windowRootElements.end(), [&window](const WIHandle &hRoot) { return hRoot.IsValid() && static_cast<const types::WIRoot *>(hRoot.get())->GetWindow() == &window; });
	if(it == m_windowRootElements.end())
		return;
	auto *elRoot = static_cast<types::WIRoot *>(it->get());
	m_windowRootElements.erase(it);
	if(elRoot) {
		auto it = std::find_if(m_rootElements.begin(), m_rootElements.end(), [elRoot](const WIHandle &handle) { return handle.get() == elRoot; });
		if(it != m_rootElements.end())
			m_rootElements.erase(it);
	}
	delete elRoot;
}
void pragma::gui::WGUI::Close()
{
	if(s_wgui == nullptr)
		return;
	std::queue<std::weak_ptr<const prosper::Window>> windows;
	for(auto &hEl : s_wgui->m_windowRootElements) {
		if(hEl.expired())
			continue;
		auto &root = *static_cast<types::WIRoot *>(hEl.get());
		auto &window = root.GetWindowPtr();
		if(window.expired())
			continue;
		windows.push(window);
	}

	while(!windows.empty()) {
		auto &w = windows.front();
		if(w.expired() == false)
			s_wgui->ClearWindow(*windows.front().lock());
		windows.pop();
	}

	types::StyledRect::clear_style_cache_buffer(s_wgui->GetContext());

	s_wgui = nullptr;
	FontManager::Close();
	types::WIText::ClearTextBuffer();
	types::WIContextMenu::SetKeyBindHandler(nullptr, nullptr);
}
bool pragma::gui::WGUI::IsOpen() { return s_wgui != nullptr; }
pragma::gui::WGUI &pragma::gui::WGUI::GetInstance() { return *s_wgui; }

pragma::gui::WGUI::WGUI(prosper::IPrContext &context, const std::weak_ptr<material::MaterialManager> &wpMatManager) : ContextObject(context), m_matManager(wpMatManager)
{
	m_typeFactory = std::make_unique<TypeFactory>();
	m_animator = std::make_unique<Animator>();
	SetMaterialLoadHandler([this](const std::string &path) -> material::Material * { return m_matManager.lock()->LoadAsset(path).get(); });

	RegisterTypes();
}

pragma::gui::WGUI::~WGUI() {}

void pragma::gui::WGUI::RegisterTypes()
{
	using namespace types;
	RegisterType<WIArrow>("WIArrow");
	RegisterType<WIBase>("WIBase");
	RegisterType<WIButton>("WIButton");
	RegisterType<WIContentWrapper>("WIContentWrapper");
	RegisterType<WIContextMenu>("WIContextMenu");
	RegisterType<WIDropDownMenu>("WIDropDownMenu");
	RegisterType<WIDropDownMenuOption>("WIDropDownMenuOption");
	RegisterType<WILine>("WILine");
	RegisterType<WIMenuItem>("WIMenuItem");
	RegisterType<WISegmentedRectSegment>("WISegmentedRectSegment");
	RegisterType<WISegmentedRect>("WISegmentedRect");
	RegisterType<WI9SliceRect>("WI9SliceRect");
	RegisterType<WIRect>("WIRect");
	RegisterType<StyledRect>("styled_rect");
	RegisterType<WIOutlinedRect>("WIOutlinedRect");
	RegisterType<WITexturedRect>("WITexturedRect");
	RegisterType<WIRoundedRect>("WIRoundedRect");
	RegisterType<WIRoundedTexturedRect>("WIRoundedTexturedRect");
	RegisterType<WIScrollBar>("WIScrollBar");
	RegisterType<WIShape>("WIShape");
	RegisterType<WITexturedShape>("WITexturedShape");
	RegisterType<WITextEntryBase>("WITextEntryBase");
	RegisterType<WITextEntry>("WITextEntry");
	RegisterType<WINumericEntry>("WINumericEntry");
	RegisterType<WIText>("WIText");
	RegisterType<WITooltip>("WITooltip");
	RegisterType<FlexBox>("FlexBox");
	static_assert(NUMBER_OF_CORE_UI_ELEMENT_TYPES == 25, "Update this variable when types are added or removed.");
}

void pragma::gui::WGUI::RegisterElement(types::WIBase &el, const std::string &className, types::WIBase *parent)
{
	el.SetIndex(m_nextGuiElementIndex++);
	el.InitializeHandle();
	if(parent != nullptr)
		el.SetParent(parent);
	else {
		auto *elBase = GetBaseElement();
		if(elBase)
			el.SetParent(elBase);
	}
	el.m_class = util::register_global_string(string::get_lower(className));
	el.Initialize();
	if(m_createCallback != nullptr)
		m_createCallback(el);
}

void pragma::gui::WGUI::SetMaterialLoadHandler(const std::function<material::Material *(const std::string &)> &handler) { m_materialLoadHandler = handler; }
const std::function<pragma::material::Material *(const std::string &)> &pragma::gui::WGUI::GetMaterialLoadHandler() const { return m_materialLoadHandler; }

double pragma::gui::WGUI::GetDeltaTime() const { return m_tDelta; }

void pragma::gui::DrawState::SetScissor(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
#ifdef WGUI_ENABLE_SANITY_EXCEPTIONS
	if(x + w > std::numeric_limits<int32_t>::max() || y + h > std::numeric_limits<int32_t>::max())
		throw std::logic_error("Scissor out of bounds!");
#endif
	scissor = {x, y, w, h};
}
void pragma::gui::DrawState::GetScissor(uint32_t &x, uint32_t &y, uint32_t &w, uint32_t &h)
{
	x = scissor.at(0u);
	y = scissor.at(1u);
	w = scissor.at(2u);
	h = scissor.at(3u);
}
bool pragma::gui::UpdatePriority::operator()(const UpdateInfo &h0, const UpdateInfo &h1) const { return h0.depth < h1.depth; }

pragma::string::Utf8String pragma::gui::LocalizedString::Resolve() const
{
	std::vector<string::Utf8String> locArgs;
	locArgs.reserve(args.size());
	for(auto &arg : args) {
		if(std::holds_alternative<string::Utf8String>(arg))
			locArgs.push_back(std::get<string::Utf8String>(arg));
		else
			locArgs.push_back(std::get<LocalizedString>(arg).Resolve());
	}
	return WGUI::GetInstance().GetLocalizedText(key, locArgs);
}

pragma::gui::WGUI::ResultCode pragma::gui::WGUI::Initialize(std::optional<Vector2i> resolution, std::optional<std::string> fontFileName) { return Initialize(resolution, fontFileName, {}); }
pragma::gui::WGUI::ResultCode pragma::gui::WGUI::Initialize(std::optional<Vector2i> resolution, std::optional<std::string> fontFileName, const std::vector<std::string> &fallbackFontFileNames)
{
	if(!FontManager::Initialize())
		return ResultCode::UnableToInitializeFontManager;

	m_time.Update();
	m_tLastThink = static_cast<double>(m_time());

	auto &context = GetContext();
	prosper::ImageFormatPropertiesQuery query {prosper::ImageCreateFlags::None, prosper::Format::R8G8B8A8_UNorm, prosper::ImageType::e2D, prosper::ImageTiling::Optimal, prosper::ImageUsageFlags::ColorAttachmentBit | prosper::ImageUsageFlags::TransferSrcBit};
	auto limits = context.GetPhysicalDeviceImageFormatProperties(query);
	if(limits.has_value()) {
		wGUI::MSAA_SAMPLE_COUNT = limits->sampleCount;
		if(wGUI::MSAA_SAMPLE_COUNT > prosper::SampleCountFlags::e8Bit)
			wGUI::MSAA_SAMPLE_COUNT = prosper::SampleCountFlags::e8Bit;
	}
	else
		wGUI::MSAA_SAMPLE_COUNT = prosper::SampleCountFlags::e1Bit;

	auto rpCreateInfo = context.GetWindow().GetStagingRenderPass().GetCreateInfo();
	for(auto &att : rpCreateInfo.attachments)
		att.sampleCount = wGUI::MSAA_SAMPLE_COUNT;
	m_msaaRenderPass = context.CreateRenderPass(rpCreateInfo);

	auto &shaderManager = context.GetShaderManager();
	shaderManager.RegisterShader("wguicolored", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderColored(context, identifier); });
	shaderManager.RegisterShader("wguicolored_cheap", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderColoredRect(context, identifier); });
	shaderManager.RegisterShader("wguicoloredline", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderColoredLine(context, identifier); });
	shaderManager.RegisterShader("wguitext", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderText(context, identifier); });
	shaderManager.RegisterShader("wguitext_cheap", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderTextRect(context, identifier); });
	shaderManager.RegisterShader("wguitext_cheap_color", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderTextRectColor(context, identifier); });
	shaderManager.RegisterShader("wguitextured", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderTextured(context, identifier); });
	shaderManager.RegisterShader("wguitextured_cheap", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderTexturedRect(context, identifier); });
	shaderManager.RegisterShader("wguitextured_expensive", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderTexturedRectExpensive(context, identifier); });
	shaderManager.RegisterShader("wguistencil", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderStencil(context, identifier); });
	shaderManager.RegisterShader("wguisubtexturedrect", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderTexturedSubRect(context, identifier); });
	shaderManager.RegisterShader("wgui_nine_slice_textured_rect", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::ShaderTexturedNineSlice(context, identifier); });
	shaderManager.RegisterShader("wgui_styled_rect", [](prosper::IPrContext &context, const std::string &identifier) { return new shaders::StyledRect(context, identifier); });

	m_shaders[math::to_integral(shaders::ShaderType::Colored)] = shaderManager.GetShader("wguicolored");
	m_shaders[math::to_integral(shaders::ShaderType::ColoredRect)] = shaderManager.GetShader("wguicolored_cheap");
	m_shaders[math::to_integral(shaders::ShaderType::ColoredLine)] = shaderManager.GetShader("wguicoloredline");
	m_shaders[math::to_integral(shaders::ShaderType::Text)] = shaderManager.GetShader("wguitext");
	m_shaders[math::to_integral(shaders::ShaderType::TextCheap)] = shaderManager.GetShader("wguitext_cheap");
	m_shaders[math::to_integral(shaders::ShaderType::TextCheapColor)] = shaderManager.GetShader("wguitext_cheap_color");
	m_shaders[math::to_integral(shaders::ShaderType::Textured)] = shaderManager.GetShader("wguitextured");
	m_shaders[math::to_integral(shaders::ShaderType::TexturedSubRect)] = shaderManager.GetShader("wguisubtexturedrect");
	m_shaders[math::to_integral(shaders::ShaderType::TexturedNineSlice)] = shaderManager.GetShader("wgui_nine_slice_textured_rect");
	m_shaders[math::to_integral(shaders::ShaderType::TexturedCheap)] = shaderManager.GetShader("wguitextured_cheap");
	m_shaders[math::to_integral(shaders::ShaderType::TexturedExpensive)] = shaderManager.GetShader("wguitextured_expensive");
	m_shaders[math::to_integral(shaders::ShaderType::StyledRect)] = shaderManager.GetShader("wgui_styled_rect");
	m_shaders[math::to_integral(shaders::ShaderType::Stencil)] = shaderManager.GetShader("wguistencil");
	static_assert(math::to_integral(shaders::ShaderType::Count) == 13, "Update this list when new shaders are added!");

	GetContext().GetPipelineLoader().Flush();

	for(auto &fileName : fallbackFontFileNames)
		FontManager::AddFallbackFont(fileName);

	// Font has to be loaded AFTER shaders have been initialized (Requires wguitext shader)
	if(!fontFileName.has_value())
		fontFileName = "dejavu/DejaVuSans-Bold.ttf";
	FontSettings settings {};
	settings.fontSize = 14;
	auto font = FontManager::LoadFont("default", *fontFileName, settings);
	settings.fontSize = 18;
	FontManager::LoadFont("default_large", *fontFileName, settings);
	settings.fontSize = 10;
	FontManager::LoadFont("default_small", *fontFileName, settings);
	settings.fontSize = 8;
	FontManager::LoadFont("default_tiny", *fontFileName, settings);
	if(font != nullptr)
		FontManager::SetDefaultFont(*font);
	else
		return ResultCode::FontNotFound;
	auto *base = AddBaseElement(&context.GetWindow());
	if(resolution.has_value())
		base->SetSize(*resolution);
	return ResultCode::Ok;
}

pragma::gui::types::FlexBox *pragma::gui::WGUI::CreateVBox(Element *parent)
{
	auto *flexBox = Create<types::FlexBox>(parent);
	if(!flexBox)
		return nullptr;
	flexBox->SetFlexDirection(types::FlexDirection::Vertical);
	return flexBox;
}
pragma::gui::types::FlexBox *pragma::gui::WGUI::CreateHBox(Element *parent)
{
	auto *flexBox = Create<types::FlexBox>(parent);
	if(!flexBox)
		return nullptr;
	flexBox->SetFlexDirection(types::FlexDirection::Horizontal);
	return flexBox;
}

prosper::IRenderPass &pragma::gui::WGUI::GetMsaaRenderPass() const { return *m_msaaRenderPass; }

pragma::material::MaterialManager &pragma::gui::WGUI::GetMaterialManager() { return *m_matManager.lock(); }

void pragma::gui::WGUI::SetCursor(platform::Cursor::Shape cursor, prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return;
	auto *elRoot = FindWindowRootElement(*window);
	if(!elRoot)
		return;
	if(elRoot->GetMainCustomCursor() == nullptr && cursor == elRoot->GetMainCursor())
		return;
	if(cursor == platform::Cursor::Shape::Hidden) {
		SetCursorInputMode(platform::CursorMode::Hidden, window);
		return;
	}
	else if(elRoot->GetMainCursor() == platform::Cursor::Shape::Hidden)
		SetCursorInputMode(platform::CursorMode::Normal, window);
	auto icursor = static_cast<uint32_t>(cursor) - static_cast<uint32_t>(platform::Cursor::Shape::Arrow);
	if(icursor > static_cast<uint32_t>(platform::Cursor::Shape::VResize))
		return;
	SetCursor(platform::Cursor::GetStandardCursor(cursor), window);
	elRoot->SetMainCursor(cursor);
	elRoot->SetMainCustomCursor(platform::CursorHandle());
}
void pragma::gui::WGUI::SetCursor(platform::Cursor &cursor, prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return;
	auto *elRoot = FindWindowRootElement(*window);
	if(!elRoot)
		return;
	auto &customCursor = elRoot->GetMainCustomCursor();
	if(customCursor.IsValid() && customCursor.get() == &cursor)
		return;
	(*window)->SetCursor(cursor);
	elRoot->SetMainCustomCursor(cursor.GetHandle());
}
void pragma::gui::WGUI::SetCursorInputMode(platform::CursorMode mode, prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return;
	(*window)->SetCursorInputMode(mode);
}
pragma::platform::Cursor::Shape pragma::gui::WGUI::GetCursor(const prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return platform::Cursor::Shape::Default;
	auto *elRoot = FindWindowRootElement(*window);
	return elRoot ? elRoot->GetMainCursor() : platform::Cursor::Shape::Default;
}
pragma::platform::CursorMode pragma::gui::WGUI::GetCursorInputMode(const prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return platform::CursorMode::Normal;
	return (*window)->GetCursorInputMode();
}
void pragma::gui::WGUI::ResetCursor(prosper::Window *window) { SetCursor(platform::Cursor::Shape::Arrow, window); }

void pragma::gui::WGUI::GetMousePos(int &x, int &y, const prosper::Window *window)
{
	window = GetWindow(window);
	if(!window) {
		x = 0;
		y = 0;
		return;
	}
	auto cursorPos = (*window)->GetCursorPos();
	x = static_cast<int>(cursorPos.x);
	y = static_cast<int>(cursorPos.y);
}

prosper::Window *pragma::gui::WGUI::FindFocusedWindow()
{
	auto *elRoot = FindFocusedWindowRootElement();
	if(!elRoot)
		return nullptr;
	return const_cast<prosper::Window *>(elRoot->GetWindow());
}
pragma::gui::types::WIRoot *pragma::gui::WGUI::FindFocusedWindowRootElement()
{
	for(auto &hEl : m_windowRootElements) {
		auto window = hEl.IsValid() ? static_cast<types::WIRoot *>(hEl.get())->GetWindow() : nullptr;
		if(!window || (*window)->IsFocused() == false)
			continue;
		return static_cast<types::WIRoot *>(hEl.get());
	}
	return nullptr;
}
prosper::Window *pragma::gui::WGUI::FindWindowUnderCursor()
{
	auto *elRoot = FindWindowRootElementUnderCursor();
	if(!elRoot)
		return nullptr;
	return const_cast<prosper::Window *>(elRoot->GetWindow());
}
pragma::gui::types::WIRoot *pragma::gui::WGUI::FindRootElementUnderCursor() { return FindWindowRootElementUnderCursor(); }
void pragma::gui::WGUI::SetLogHandler(const std::function<void(std::string_view, pragma::util::LogSeverity)> &logger) { m_logHandler = logger; }
void pragma::gui::WGUI::Log(std::string_view msg, util::LogSeverity severity) const
{
	if(!m_logHandler)
		return;
	m_logHandler(msg, severity);
}
void pragma::gui::WGUI::SetHoverCheckEnabled(bool enabled) { m_hoverCheckEnabled = enabled; }
bool pragma::gui::WGUI::IsHoverCheckEnabled() const { return m_hoverCheckEnabled; }
void pragma::gui::WGUI::SetCursorMoveCheckEnabled(bool enabled) { m_cursorMoveCheckEnabled = enabled; }
bool pragma::gui::WGUI::IsCursorMoveCheckEnabled() const { return m_cursorMoveCheckEnabled; }
size_t pragma::gui::WGUI::GetLastThinkIndex() const { return m_thinkIndex; }
void pragma::gui::WGUI::BeginDraw()
{
	GetInstance().SetLockedForDrawing(true);
	FontManager::UpdateDirtyFonts();
}
void pragma::gui::WGUI::EndDraw() { GetInstance().SetLockedForDrawing(false); }
void pragma::gui::WGUI::Think(const std::shared_ptr<prosper::IPrimaryCommandBuffer> &drawCmd)
{
	while(!m_removeQueue.empty()) {
		auto &hEl = m_removeQueue.front();
		if(hEl.IsValid())
			hEl->Remove();
		m_removeQueue.pop();
	}

	m_time.Update();
	auto t = m_time();
	m_tDelta = static_cast<double>(t - m_tLastThink);
	m_tLastThink = static_cast<double>(t);

	m_animator->Update(m_tDelta);

	if(m_thinkingElementsDirty) {
		std::stable_sort(m_thinkingElements.begin(), m_thinkingElements.end(), [](const WIHandle &a, const WIHandle &b) {
			auto aDepth = a.IsValid() ? a->GetDepth() : std::numeric_limits<uint32_t>::max();
			auto bDepth = b.IsValid() ? b->GetDepth() : std::numeric_limits<uint32_t>::max();
			return aDepth < bDepth;
		});
		m_thinkingElementsDirty = false;
	}

	auto n = m_thinkingElements.size();
	for(size_t i = 0; i < math::min(n, m_thinkingElements.size());) {
		auto &hEl = m_thinkingElements.at(i);
		if(hEl.IsValid() == false) {
			m_thinkingElements.erase(m_thinkingElements.begin() + i);
			continue;
		}
		auto *pEl = hEl.get();
		pEl->Think(drawCmd);

		// Calling 'Think' may have removed the element from the thinking elements,
		// so we must only increment i if that wasn't the case.
		if(i < m_thinkingElements.size() && m_thinkingElements.at(i).get() == pEl)
			++i;
	}

	if(m_bGUIUpdateRequired) {
		m_bGUIUpdateRequired = false;

		while(!m_updateQueue.empty()) {
			auto updateInfo = m_updateQueue.top();
			m_updateQueue.pop();
			auto &hEl = updateInfo.element;
			m_currentUpdateDepth = updateInfo.depth;
			if(hEl.valid()) {
				auto *el = const_cast<types::WIBase *>(hEl.get());
				if(updateInfo.element.valid() && math::is_flag_set(updateInfo.element->m_stateFlags, types::WIBase::StateFlags::UpdateScheduledBit)) {
					auto &el = *updateInfo.element;
					if(el.IsVisible() || el.ShouldThinkIfInvisible()) {
						el.m_lastThinkUpdateIndex = m_thinkIndex;
						el.Update();
						math::set_flag(el.m_stateFlags, types::WIBase::StateFlags::UpdateScheduledBit, false);
					}
					else {
						math::set_flag(el.m_stateFlags, types::WIBase::StateFlags::ScheduleUpdateOnVisible, true);
						math::set_flag(el.m_stateFlags, types::WIBase::StateFlags::UpdateScheduledBit, false);
					}
				}
			}
		}
		m_currentUpdateDepth = {};
	}

	auto *window = FindWindowUnderCursor();
	auto *elBase = window ? GetBaseElement(window) : nullptr;
	if(!elBase) {
		++m_thinkIndex;
		return;
	}
	auto *el = GetCursorGUIElement(elBase, [](types::WIBase *el) -> bool { return el->GetCursor() != platform::Cursor::Shape::Default; }, window);
	while(el && el->GetCursor() == platform::Cursor::Shape::Default)
		el = el->GetParent();
	SetCursor(el ? el->GetCursor() : platform::Cursor::Shape::Arrow, window);

	++m_thinkIndex;
}

void pragma::gui::WGUI::ScheduleElementForUpdate(types::WIBase &el, bool force)
{
	if(!force && math::is_flag_set(el.m_stateFlags, types::WIBase::StateFlags::UpdateScheduledBit))
		return;
	m_bGUIUpdateRequired = true;
	math::set_flag(el.m_stateFlags, types::WIBase::StateFlags::UpdateScheduledBit, true);
	m_updateQueue.push({el.GetHandle(), el.GetDepth()});
}

void pragma::gui::WGUI::Draw(types::WIBase &el, prosper::IRenderPass &rp, prosper::IFramebuffer &fb, prosper::ICommandBuffer &drawCmd)
{
	auto baseCmd = drawCmd.shared_from_this();
	if(el.IsVisible() == false)
		return;
	el.Draw(el.GetWidth(), el.GetHeight(), baseCmd);
}

void pragma::gui::WGUI::Draw(const prosper::Window &window, prosper::ICommandBuffer &drawCmd)
{
	auto rt = window.GetStagingRenderTarget();
	auto *el = GetBaseElement(&window);
	if(rt && el)
		Draw(*el, rt->GetRenderPass(), rt->GetFramebuffer(), drawCmd);
}

pragma::gui::types::WIBase *pragma::gui::WGUI::Create(std::string classname, types::WIBase *parent)
{
	string::to_lower(classname);
	auto &map = GetTypeFactory();
	types::WIBase *(*factory)(void) = map.FindFactory(classname);
	if(factory != nullptr) {
		auto *p = factory();
		p->m_class = util::register_global_string(string::get_lower(classname));
		if(parent != nullptr)
			p->SetParent(parent);
		return p;
	}
	return nullptr;
}

void pragma::gui::WGUI::SetupElement(types::WIBase &el, const std::string className) { el.m_class = util::register_global_string(string::get_lower(className)); }

pragma::gui::types::WIRoot *pragma::gui::WGUI::GetBaseElement(const prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return nullptr;
	return FindWindowRootElement(*window);
}

pragma::gui::types::WIBase *pragma::gui::WGUI::GetFocusedElement(const prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return GetFocusedElement(static_cast<types::WIRoot *>(nullptr));
	auto *el = FindWindowRootElement(*window);
	if(!el)
		return nullptr;
	return GetFocusedElement(el);
}
uint32_t pragma::gui::WGUI::GetFocusCount(const prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return GetFocusCount(static_cast<types::WIRoot *>(nullptr));
	auto *el = FindWindowRootElement(*window);
	if(!el)
		return 0;
	return GetFocusCount(el);
}
void pragma::gui::WGUI::IncrementFocusCount(const prosper::Window *window)
{
	window = GetWindow(window);
	if(!window)
		return IncrementFocusCount(static_cast<types::WIRoot *>(nullptr));
	auto *el = FindWindowRootElement(*window);
	if(!el)
		return;
	return IncrementFocusCount(el);
}

pragma::gui::types::WIRoot *pragma::gui::WGUI::AddBaseElement(const prosper::Window *window)
{
	if(window) {
		auto *el = GetBaseElement(window);
		if(el)
			return el;
		el = AddBaseElement();
		if(!el)
			return nullptr;
		auto size = (*window)->GetSize();
		el->SetSize(size);
		el->SetWindow(window->shared_from_this());
		m_windowRootElements.push_back(el->GetHandle());
		const_cast<prosper::Window *>(window)->AddClosedListener([this, window]() { ClearWindow(*window); });
		el->AddCallback("OnRemove", FunctionCallback<void>::Create([this, window]() { ClearWindow(*window); }));
		return el;
	}
	auto *el = new types::WIRoot;
	el->InitializeHandle();
	el->Initialize();
	m_rootElements.push_back(el->GetHandle());
	el->Setup();
	return el;
}

static std::unordered_set<pragma::gui::types::WIBase *> g_exemptFromFocus;
void pragma::gui::WGUI::SetFocusEnabled(const prosper::Window &window, bool enabled)
{
	auto *elRoot = const_cast<WGUI *>(this)->FindWindowRootElement(window);
	if(!elRoot)
		return;
	elRoot->SetFocusEnabled(enabled);
}
bool pragma::gui::WGUI::IsFocusEnabled(const prosper::Window &window) const
{
	auto *elRoot = const_cast<WGUI *>(this)->FindWindowRootElement(window);
	if(!elRoot)
		return false;
	return elRoot->IsFocusEnabled();
}
void pragma::gui::WGUI::ClearFocus(types::WIBase &el)
{
	auto *window = el.GetRootWindow();
	if(!window)
		return;
	auto *elRoot = FindWindowRootElement(*window);
	if(!elRoot)
		return;
	std::function<void(types::WIBase &)> fAddElement = nullptr;
	fAddElement = [&fAddElement](types::WIBase &el) {
		g_exemptFromFocus.insert(&el);
		**el.m_bHasFocus = false;
		el.m_stateFlags &= ~types::WIBase::StateFlags::TrapFocusBit;
		for(auto &hChild : *el.GetChildren()) {
			if(!hChild.IsValid())
				continue;
			fAddElement(*hChild);
		}
	};
	fAddElement(el);

	auto *focusedElement = elRoot->GetFocusedElement();
	if(g_exemptFromFocus.find(focusedElement) != g_exemptFromFocus.end())
		elRoot->SetFocusedElement(nullptr);
	auto &focusTrapStack = elRoot->GetFocusTrapStack();
	for(auto it = focusTrapStack.begin(); it != focusTrapStack.end();) {
		auto &hEl = *it;
		if(g_exemptFromFocus.find(hEl.get()) == g_exemptFromFocus.end()) {
			++it;
			continue;
		}
		it = focusTrapStack.erase(it);
	}

	elRoot->RestoreTrappedFocus(); // g_exemptFromFocus will ensure that during this call none of the elements will regain focus
	g_exemptFromFocus.clear();
}

bool pragma::gui::WGUI::SetFocusedElement(types::WIBase *gui, types::WIRoot *optElRoot)
{
	if(g_exemptFromFocus.find(gui) != g_exemptFromFocus.end())
		return false;
	auto *elRoot = GetRootElement(optElRoot);
	if(!elRoot)
		return false;
	auto *window = elRoot->GetWindow();
	auto *pPrevFocused = elRoot->GetFocusedElement();
	auto &context = GetContext();
	if(gui != nullptr && pPrevFocused != nullptr) {
		types::WIBase *root = elRoot;
		types::WIBase *parent = pPrevFocused;
		while(parent != nullptr && parent != root && parent != elRoot->GetFocusedElement()) {
			if(parent->IsFocusTrapped())
				return false;
			parent = parent->GetParent();
		}
		elRoot->GetFocusedElement()->KillFocus(true);
	}
	if(gui == nullptr) {
		if(window)
			(*window)->SetCursorInputMode(platform::CursorMode::Disabled);
		elRoot->SetFocusedElement(nullptr);
		if(m_onFocusChangedCallback != nullptr)
			m_onFocusChangedCallback(pPrevFocused, elRoot->GetFocusedElement());
		return true;
	}
	if(window)
		(*window)->SetCursorInputMode(platform::CursorMode::Normal);

	elRoot->SetFocusedElement(gui);
	elRoot->SetFocusCount(elRoot->GetFocusCount() + 1);
	if(m_onFocusChangedCallback != nullptr)
		m_onFocusChangedCallback(pPrevFocused, elRoot->GetFocusedElement());
	return true;
}

void pragma::gui::WGUI::IncrementFocusCount(types::WIRoot *optElRoot)
{
	optElRoot = GetRootElement(optElRoot);
	if(!optElRoot)
		return;
	optElRoot->SetFocusCount(optElRoot->GetFocusCount() + 1);
}

uint32_t pragma::gui::WGUI::GetFocusCount(const types::WIRoot *optElRoot)
{
	optElRoot = GetRootElement(optElRoot);
	if(!optElRoot)
		return 0;
	return optElRoot->GetFocusCount();
}

pragma::gui::types::WIBase *pragma::gui::WGUI::GetFocusedElement(const types::WIRoot *optElRoot)
{
	optElRoot = GetRootElement(optElRoot);
	if(!optElRoot)
		return nullptr;
	return optElRoot->IsFocusEnabled() ? const_cast<types::WIBase *>(optElRoot->GetFocusedElement()) : nullptr;
}

pragma::gui::types::WIBase *pragma::gui::WGUI::FindByFilter(const std::function<bool(types::WIBase &)> &filter, const prosper::Window *window) const
{
	std::function<types::WIBase *(types::WIBase &)> fIterate = nullptr;
	fIterate = [&filter, &fIterate](types::WIBase &el) -> types::WIBase * {
		for(auto &hChild : *el.GetChildren()) {
			if(hChild.IsValid() == false)
				continue;
			if(filter(*hChild.get()))
				return hChild.get();
			auto *child = fIterate(*hChild.get());
			if(child)
				return child;
		}
		return nullptr;
	};
	if(!window) {
		for(auto &hEl : m_windowRootElements) {
			if(hEl.expired())
				continue;
			auto *window = static_cast<const types::WIRoot *>(hEl.get())->GetWindow();
			if(!window)
				continue;
			auto *el = FindByFilter(filter, window);
			if(el)
				return el;
		}
		return nullptr;
	}
	auto *root = const_cast<WGUI *>(this)->GetBaseElement(window);
	return root ? fIterate(*root) : nullptr;
}
pragma::gui::types::WIBase *pragma::gui::WGUI::FindByIndex(uint64_t index) const
{
	return FindByFilter([index](types::WIBase &el) -> bool { return el.GetIndex() == index; });
}

prosper::Window *pragma::gui::WGUI::FindWindow(types::WIBase &elRoot)
{
	auto it = std::find_if(m_windowRootElements.begin(), m_windowRootElements.end(), [&elRoot](const WIHandle &hEl) { return hEl.get() == &elRoot; });
	auto *window = (it != m_windowRootElements.end()) ? static_cast<types::WIRoot *>(it->get())->GetWindow() : nullptr;
	return window && window->IsValid() ? window : nullptr;
}

void pragma::gui::WGUI::RemoveSafely(types::WIBase &gui) { m_removeQueue.push(gui.GetHandle()); }

void pragma::gui::WGUI::Remove(types::WIBase &gui)
{
	if(typeid(gui) == typeid(types::WIRoot)) {
		auto it = std::find_if(m_rootElements.begin(), m_rootElements.end(), [&gui](const WIHandle &h) { return h.get() == &gui; });
		if(it != m_rootElements.end())
			m_rootElements.erase(it);
		delete &gui;
		return;
	}
	auto hEl = gui.GetHandle();
	if(m_removeCallback != nullptr)
		m_removeCallback(gui);
	if(!hEl.IsValid())
		return;
	if(&gui == GetFocusedElement(gui.GetRootWindow())) {
		gui.TrapFocus(false);
		gui.KillFocus();
	}
	delete &gui;
}

void pragma::gui::WGUI::ClearSkin()
{
	if(m_skin == nullptr)
		return;
	auto *elBase = GetBaseElement();
	if(!elBase) {
		m_skin = nullptr;
		return;
	}
	for(auto &hEl : m_rootElements) {
		if(!hEl.IsValid())
			continue;
		hEl->ResetSkin();
	}
	m_skin = nullptr;
}

pragma::gui::WISkin *pragma::gui::WGUI::RegisterSkin(std::string id, std::unique_ptr<WISkin> &&skin)
{
	string::to_lower(id);
	auto it = m_skins.find(id);
	if(it != m_skins.end()) {
		auto curSkin = std::move(it->second);
		m_skins.erase(it);

		std::vector<WIHandle> elements;
		std::function<void(types::WIBase &)> findSkinElements = nullptr;
		findSkinElements = [&findSkinElements, &curSkin, &elements](types::WIBase &el) {
			for(auto &hChild : *el.GetChildren()) {
				if(!hChild.IsValid())
					continue;
				findSkinElements(*hChild.get());
			}
			if(el.m_skin != curSkin.get())
				return;
			if(elements.size() == elements.capacity())
				elements.reserve(elements.size() * 1.5 + 100);
			elements.push_back(el.GetHandle());
			el.m_skin = nullptr;
		};
		for(auto &hEl : GetInstance().GetBaseElements()) {
			if(!hEl.IsValid())
				continue;
			findSkinElements(const_cast<types::WIBase &>(*hEl.get()));
		}
		skin->SetIdentifier(id);
		auto *pSkin = skin.get();
		m_skins[id] = std::move(skin);

		if(m_skin == curSkin.get())
			ClearSkin();

		for(auto &hEl : elements) {
			if(!hEl.IsValid())
				continue;
			hEl->SetSkin(id);
			// hEl->RefreshSkin();
		}
		return pSkin;
	}
	auto *pSkin = skin.get();
	pSkin->SetIdentifier(id);
	m_skins[id] = std::move(skin);
	return pSkin;
}

pragma::gui::ConfigSkin *pragma::gui::WGUI::LoadSkin(std::string_view skinName)
{
	auto filePath = util::DirPath("scripts/ui/skins/") / std::string {skinName};
	auto candidate = filePath.GetString() + ".udm_b";
	if(!fs::exists(candidate))
		candidate = filePath.GetString() + ".udm";
	filePath = candidate;
	auto &fileName = filePath.GetString();
	auto f = fs::open_file(fileName, fs::FileMode::Read | fs::FileMode::Binary);
	if(!f) {
		Log(std::format("Failed to load json skin '{}': File not found!", fileName), util::LogSeverity::Error);
		return nullptr;
	}
	if(!m_defaultSkinFactory) {
		Log(std::format("Failed to load json skin '{}': No default skin factory defined!", fileName), util::LogSeverity::Error);
		return nullptr;
	}
	auto *skin = m_defaultSkinFactory();
	if(!skin) {
		Log(std::format("Failed to load json skin '{}': Skin factory failed to create skin!", fileName), util::LogSeverity::Error);
		return nullptr;
	}
	auto pskin = std::unique_ptr<WISkin> {skin};
	auto fptr = std::make_unique<fs::File>(f);
	if(auto result = skin->LoadUdm(std::move(fptr)); !result) {
		Log(std::format("Failed to load json skin '{}': {}", fileName, result.error()), util::LogSeverity::Error);
		return nullptr;
	}
	RegisterSkin(std::string {skinName}, std::move(pskin));
	return skin;
}

void pragma::gui::WGUI::SetDefaultSkinFactory(const std::function<ConfigSkin *()> &factory) { m_defaultSkinFactory = factory; }

void pragma::gui::WGUI::SetSkin(std::string skin)
{
	string::to_lower(skin);
	auto it = m_skins.find(skin);
	if(m_skin != nullptr && it != m_skins.end() && it->second.get() == m_skin)
		return;
	for(auto &hEl : m_rootElements) {
		if(hEl.IsValid() == false)
			continue;
		hEl->ResetSkin();
	}
	if(it == m_skins.end()) {
		m_skin = nullptr;
		return;
	}
	m_skin = it->second.get();
	if(m_skin == nullptr)
		return;
	for(auto &hEl : m_rootElements) {
		if(hEl.IsValid() == false)
			continue;
		hEl->ApplySkin(m_skin);
	}
}
pragma::gui::WISkin *pragma::gui::WGUI::GetSkin() { return m_skin; }
pragma::gui::WISkin *pragma::gui::WGUI::GetSkin(std::string name)
{
	auto it = m_skins.find(name);
	if(it == m_skins.end())
		return nullptr;
	return it->second.get();
}
std::string pragma::gui::WGUI::GetSkinName()
{
	if(m_skin == nullptr)
		return "";
	return m_skin->m_identifier;
}
void pragma::gui::WGUI::ClearSkins()
{
	m_skin = nullptr;
	m_skins.clear();
}

void pragma::gui::WGUI::SetCreateCallback(const std::function<void(types::WIBase &)> &onCreate) { m_createCallback = onCreate; }
void pragma::gui::WGUI::SetRemoveCallback(const std::function<void(types::WIBase &)> &onRemove) { m_removeCallback = onRemove; }
void pragma::gui::WGUI::SetFocusCallback(const std::function<void(types::WIBase *, types::WIBase *)> &onFocusChanged) { m_onFocusChangedCallback = onFocusChanged; }

void pragma::gui::WGUI::SetLocaleResolver(const LocaleResolver &resolver) { m_localeResolver = resolver; }
pragma::string::Utf8String pragma::gui::WGUI::GetLocalizedText(const std::string &key, const std::vector<string::Utf8String> &args) const
{
	if(!m_localeResolver)
		return key;
	return m_localeResolver(key, args);
}
void pragma::gui::WGUI::RefreshLocale()
{
	if(!m_localeResolver)
		return;
	std::function<void(types::WIBase &)> applyToTextElements;
	applyToTextElements = [&applyToTextElements](types::WIBase &el) {
		el.RefreshLocale();
		for(auto &hChild : el.m_children) {
			if(!hChild.IsValid())
				continue;
			applyToTextElements(*hChild.get());
		}
	};
	for(auto &hEl : m_rootElements) {
		if(hEl.IsValid() == false)
			continue;
		applyToTextElements(*hEl.get());
	}
}

void pragma::gui::WGUI::SetUiMouseButtonCallback(const std::function<void(types::WIBase &, platform::MouseButton, platform::KeyState, platform::Modifier)> &onMouseButton) { m_mouseButtonCallback = onMouseButton; }
void pragma::gui::WGUI::SetUiKeyboardCallback(const std::function<void(types::WIBase &, platform::Key, int, platform::KeyState, platform::Modifier)> &onKeyEvent) { m_keyboardCallback = onKeyEvent; }
void pragma::gui::WGUI::SetUiCharCallback(const std::function<void(types::WIBase &, unsigned int)> &onCharEvent) { m_charCallback = onCharEvent; }
void pragma::gui::WGUI::SetUiScrollCallback(const std::function<void(types::WIBase &, Vector2)> &onScrollCallback) { m_scrollCallback = onScrollCallback; }

pragma::gui::types::WIRoot *pragma::gui::WGUI::GetRootElement(types::WIRoot *elRoot)
{
	if(!elRoot) {
		auto &window = GetContext().GetWindow();
		elRoot = FindWindowRootElement(window);
	}
	return elRoot;
}
prosper::Window *pragma::gui::WGUI::GetWindow(prosper::Window *window)
{
	if(window && window->IsValid() == false)
		window = nullptr;
	else if(!window) {
		window = &GetContext().GetWindow();
		if(window && window->IsValid() == false)
			window = nullptr;
	}
	return window;
}
pragma::gui::types::WIRoot *pragma::gui::WGUI::FindWindowRootElement(const prosper::Window &window)
{
	auto it = std::find_if(m_windowRootElements.begin(), m_windowRootElements.end(), [&window](const WIHandle &hEl) {
		if(hEl.expired())
			return false;
		auto *ptrWindow = static_cast<const types::WIRoot *>(hEl.get())->GetWindow();
		return ptrWindow ? ptrWindow == &window : false;
	});
	return (it != m_windowRootElements.end()) ? static_cast<types::WIRoot *>(it->get()) : nullptr;
}

pragma::gui::types::WIRoot *pragma::gui::WGUI::FindWindowRootElementUnderCursor()
{
	types::WIRoot *rootCandidate = nullptr;
	for(auto &hEl : m_windowRootElements) {
		auto *elRoot = static_cast<types::WIRoot *>(hEl.get());
		if(!elRoot)
			continue;
		auto *window = elRoot->GetWindow();
		if(!window || window->IsValid() == false)
			continue;
		auto pos = (*window)->GetCursorPos();
		auto size = (*window)->GetSize();
		if(pos.x >= 0 && pos.y >= 0 && pos.x < size.x && pos.y < size.y) {
			rootCandidate = elRoot;
			if((*window)->IsFocused())
				return rootCandidate;
		}
	}
	return rootCandidate;
}

bool pragma::gui::WGUI::HandleJoystickInput(prosper::Window &window, const platform::Joystick &joystick, uint32_t key, platform::KeyState state) { return types::WIBase::__wiJoystickCallback(window, joystick, key, state); }

bool pragma::gui::WGUI::HandleMouseInput(prosper::Window &window, platform::MouseButton button, platform::KeyState state, platform::Modifier mods) { return types::WIBase::__wiMouseButtonCallback(window, button, state, mods); }

bool pragma::gui::WGUI::HandleKeyboardInput(prosper::Window &window, platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods) { return types::WIBase::__wiKeyCallback(window, key, scanCode, state, mods); }

bool pragma::gui::WGUI::HandleCharInput(prosper::Window &window, unsigned int c) { return types::WIBase::__wiCharCallback(window, c); }

bool pragma::gui::WGUI::HandleScrollInput(prosper::Window &window, Vector2 offset) { return types::WIBase::__wiScrollCallback(window, offset); }

bool pragma::gui::WGUI::HandleFileDragEnter(prosper::Window &window) { return types::WIBase::__wiFileDragEnterCallback(window); }
bool pragma::gui::WGUI::HandleFileDragExit(prosper::Window &window) { return types::WIBase::__wiFileDragExitCallback(window); }
bool pragma::gui::WGUI::HandleFileDrop(prosper::Window &window, const std::vector<std::string> &files) { return types::WIBase::__wiFileDropCallback(window, files); }

void pragma::gui::WGUI::HandleIMEStatusChanged(prosper::Window &window, bool imeEnabled)
{
	auto *elRoot = FindWindowRootElement(window);
	if(!elRoot)
		return;
	elRoot->UpdateIMETarget();
}

static pragma::gui::types::WIBase *check_children(pragma::gui::types::WIBase *gui, int x, int y, int32_t &bestZPos, const std::function<bool(pragma::gui::types::WIBase *)> &condition)
{
	if(gui->IsVisible() == false || gui->PosInBounds(x, y) == false)
		return nullptr;
	auto children = *gui->GetChildren();

	// Children are sorted by zpos, with the highest zpos being at the end, so we have
	// to reverse iterate (since higher zpos has higher priority).
	for(auto it = children.rbegin(); it != children.rend(); ++it) {
		auto &hnd = *it;
		if(hnd.IsValid() == false)
			continue;
		auto *el = hnd.get();
		int childBestZpos = -1;
		auto *pChild = check_children(el, x, y, childBestZpos, condition);
		if(pChild)
			return pChild;
	}

	// None of our children were viable, check if we're viable
	if(condition == nullptr || condition(gui)) {
		auto zPos = gui->GetZPos();
		if(zPos > bestZPos)
			bestZPos = zPos;
		return gui;
	}
	return nullptr;
}
static pragma::gui::types::WIBase *check_children(pragma::gui::types::WIBase *gui, int x, int y, const std::function<bool(pragma::gui::types::WIBase *)> &condition)
{
	int32_t bestZPos = -1;
	return check_children(gui, x, y, bestZPos, condition);
}

pragma::gui::types::WIBase *pragma::gui::WGUI::GetGUIElement(types::WIBase *el, int32_t x, int32_t y, const std::function<bool(types::WIBase *)> &condition, const prosper::Window *window) { return check_children(el ? el : GetBaseElement(window), x, y, condition); }

pragma::gui::types::WIBase *pragma::gui::WGUI::GetCursorGUIElement(types::WIBase *el, const std::function<bool(types::WIBase *)> &condition, const prosper::Window *window)
{
	int32_t x, y;
	GetMousePos(x, y, window);
	return GetGUIElement(el, x, y, condition, window);
}
