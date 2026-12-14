// SPDX-FileCopyrightText: (c) 2026 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module;

#include <glaze/glaze.hpp>

module pragma.gui;

import :config_skin;

struct pragma::gui::Style::PropertyMap {
	string::OrderedStringMap<glz::generic_u64> properties;
	bool hasStateDescendants = false;
};

pragma::gui::Style::Style() : propertyMap {std::make_unique<PropertyMap>()} {}
pragma::gui::Style::Style(Style &&other) : Style {} { operator=(std::move(other)); }
pragma::gui::Style::Style(const Style &other) : Style {} { operator=(other); }
pragma::gui::Style::~Style() {}

pragma::gui::Style &pragma::gui::Style::operator=(const Style &other)
{
	*propertyMap = *other.propertyMap;
	descendants = other.descendants;
	decorators = other.decorators;
	return *this;
}
pragma::gui::Style &pragma::gui::Style::operator=(Style &&other)
{
	propertyMap = std::move(other.propertyMap);
	descendants = std::move(other.descendants);
	decorators = std::move(other.decorators);
	return *this;
}

static const glz::generic_u64 *find_property(const pragma::string::OrderedStringMap<glz::generic_u64> &props, std::string_view propName)
{
	auto it = props.find(propName);
	if(it == props.end())
		return nullptr;
	return &it->second;
}

std::optional<pragma::gui::StyleProperty> pragma::gui::Style::FindProperty(std::string_view name) const
{
	auto *prop = find_property(propertyMap->properties, name);
	if(!prop)
		return {};
	return StyleProperty {name, static_cast<JsonData>(prop)};
}

pragma::string::OrderedStringMap<pragma::gui::StyleProperty> pragma::gui::Style::GetProperties() const
{
	string::OrderedStringMap<StyleProperty> props;
	for(auto &[name, prop] : propertyMap->properties)
		props[name] = {{}, &prop};
	return props;
}

namespace pragma::gui {
	struct JsonSkinClass {
		JsonSkinClass() = default;
		JsonSkinClass(const JsonSkinClass &) = delete;
		JsonSkinClass &operator=(const JsonSkinClass &) = delete;

		string::StringMap<glz::generic_u64> properties;
		string::StringMap<std::unique_ptr<JsonSkinClass>> descendants;
		string::StringMap<std::unique_ptr<JsonSkinClass>> states;
		string::StringMap<std::unique_ptr<JsonSkinClass>> decorators;
		std::vector<std::string> inherits;

		JsonSkinClass *Copy() const;

		void MergeFrom(const JsonSkinClass &baseClass);
	};

	udm::Type get_json_udm_type(const glz::generic_u64 &j)
	{
		if(j.is_boolean())
			return udm::Type::Boolean;
		if(j.is_double())
			return udm::Type::Double;
		if(j.is_int64())
			return udm::Type::Int64;
		if(j.is_null())
			return udm::Type::Nil;
		if(j.is_string())
			return udm::Type::String;
		if(j.is_uint64())
			return udm::Type::UInt64;
		return udm::Type::Invalid;
	}
	udm::Type get_json_udm_type(JsonData jptr) { return get_json_udm_type(*static_cast<const glz::generic_u64 *>(jptr)); }

	bool is_json_array(JsonData jptr)
	{
		auto &j = *static_cast<const glz::generic_u64 *>(jptr);
		return j.is_array();
	}
	size_t get_json_array_size(JsonData jptr)
	{
		auto &j = *static_cast<const glz::generic_u64 *>(jptr);
		if(!j.is_array())
			return 0;
		auto &a = j.get_array();
		return a.size();
	}
	JsonData get_json_array_value(JsonData jptr, size_t index)
	{
		auto &j = *static_cast<const glz::generic_u64 *>(jptr);
		if(!j.is_array())
			return nullptr;
		auto &a = j.get_array();
		return &a.at(index);
	}

	template<typename T>
	    requires(is_json_type<T>)
	T get_generic_json_value(JsonData jptr)
	{
		auto &j = *static_cast<const glz::generic_u64 *>(jptr);
		return j.get<T>();
	}

	template<>
	DLLWGUI udm::Boolean get_json_value<udm::Boolean>(JsonData jptr)
	{
		return get_generic_json_value<udm::Boolean>(jptr);
	}
	template<>
	DLLWGUI udm::Double get_json_value<udm::Double>(JsonData jptr)
	{
		return get_generic_json_value<udm::Double>(jptr);
	}
	template<>
	DLLWGUI udm::Int64 get_json_value<udm::Int64>(JsonData jptr)
	{
		return get_generic_json_value<udm::Int64>(jptr);
	}
	template<>
	DLLWGUI udm::String get_json_value<udm::String>(JsonData jptr)
	{
		return get_generic_json_value<udm::String>(jptr);
	}
	template<>
	DLLWGUI udm::UInt64 get_json_value<udm::UInt64>(JsonData jptr)
	{
		return get_generic_json_value<udm::UInt64>(jptr);
	}

	template<typename T>
	    requires(is_json_type<T>)
	T get_value(const glz::generic_u64 &j)
	{
		if constexpr(std::is_same_v<T, udm::Nil>)
			return udm::Nil {};
		else
			return j.get<T>();
		std::unreachable();
	}

	using JsonMaterialMap = std::unordered_map<std::string, glz::generic_u64>;
	class JsonSkinBase {
	  public:
		struct Settings {
			glz::generic_u64 jsonData;
		};

		JsonSkinBase();

		void Load(Settings &settings);

		std::optional<Style> ComputeStyle(types::WIBase &el) const;
		void ClearCache(types::WIBase &el);
		udm::Element *GetCacheData(types::WIBase &el, bool init = true) const;
		const std::unordered_map<std::string, glz::generic_u64> &GetConstants() const { return m_constants; }

		const std::unordered_map<util::GString, ConfigSkin::StyleClassState> &GetStyleClassStates() const { return m_styleClassStates; }
	  protected:
		JsonSkinClass m_rootClass;
		std::unique_ptr<JsonSkinClass> m_unresolvedRootClass;             // merged with bases, with $ variables still unresolved
		std::unordered_map<std::string, glz::generic_u64> m_rawConstants; // Unresolved
		std::unordered_map<std::string, glz::generic_u64> m_constants;    // Constants with resolved variables

		mutable std::unordered_map<types::WIBase *, udm::PProperty> m_cacheData;
		JsonMaterialMap m_rawMaterials;
		std::unordered_map<std::string, std::shared_ptr<material::Material>> m_materials;
		mutable std::unordered_map<util::GString, ConfigSkin::StyleClassState> m_styleClassStates;

		void ResolveConstants();
		void ParseConstants(const glz::generic_u64 &j);
		void ParseFonts(const glz::generic_u64 &j);
		void ParseClass(const glz::generic_u64 &j, JsonSkinClass &outClass, bool rootLevel = false);

		void ResolveVariables(JsonSkinClass &cl);
		void ResolveVariables(string::StringMap<glz::generic_u64> &properties);
		void ResolveMixins(JsonSkinClass &target, const JsonSkinClass &root);
		void ParseMaterials(const glz::generic_u64 &theme);
		JsonMaterialMap ResolveMaterials() const;
		void GenerateMaterials(const JsonMaterialMap &materials);
		void MergeBaseSkin(const JsonSkinClass &baseRoot, JsonSkinClass &cl);
	};

	static const glz::generic_u64 &get_json_data(JsonData json) { return *static_cast<const glz::generic_u64 *>(json); }
}

pragma::gui::JsonSkinClass *pragma::gui::JsonSkinClass::Copy() const
{
	JsonSkinClass *other = new JsonSkinClass();
	other->properties = properties;
	other->inherits = inherits;

	for(const auto &[key, child] : descendants)
		other->descendants.insert({key, std::unique_ptr<JsonSkinClass>(child->Copy())});
	for(const auto &[key, state] : states)
		other->states.insert({key, std::unique_ptr<JsonSkinClass>(state->Copy())});
	for(const auto &[key, decorator] : decorators)
		other->decorators.insert({key, std::unique_ptr<JsonSkinClass>(decorator->Copy())});
	return other;
}

void pragma::gui::JsonSkinClass::MergeFrom(const JsonSkinClass &baseClass)
{
	for(const auto &[key, val] : baseClass.properties) {
		if(properties.find(key) == properties.end())
			properties[key] = val;
	}

	for(const auto &[key, baseChild] : baseClass.descendants) {
		auto it = descendants.find(key);
		if(it == descendants.end())
			descendants[key] = std::unique_ptr<JsonSkinClass>(baseChild->Copy());
		else
			it->second->MergeFrom(*baseChild);
	}

	for(const auto &[key, baseState] : baseClass.states) {
		auto it = states.find(key);
		if(it == states.end())
			states[key] = std::unique_ptr<JsonSkinClass>(baseState->Copy());
		else
			it->second->MergeFrom(*baseState);
	}

	for(const auto &[key, baseDecorator] : baseClass.decorators) {
		auto it = decorators.find(key);
		if(it == decorators.end())
			decorators[key] = std::unique_ptr<JsonSkinClass>(baseDecorator->Copy());
		else
			it->second->MergeFrom(*baseDecorator);
	}
}

static void to_udm_object(const glz::generic_u64 &j, udm::LinkedPropertyWrapper e);
static void to_udm_data(std::string_view key, const glz::generic_u64 &j, udm::LinkedPropertyWrapper e)
{
	if(j.is_array()) {
		auto &a = j.get_array();
		if(a.empty())
			return;
		auto &first = a.front();
		auto type = pragma::gui::get_json_udm_type(first);
		if(type == udm::Type::Invalid)
			return;
		auto n = a.size();
		auto udmArray = e.AddArray(key, n, type);
		udm::visit(type, [n, &udmArray, &a](auto tag) {
			using T = decltype(tag)::type;
			if constexpr(pragma::gui::is_json_type<T>) {
				for(size_t i = 0; i < n; ++i)
					udmArray[i] = pragma::gui::get_value<T>(a[i]);
			}
		});
		return;
	}
	if(j.is_object()) {
		auto sub = e[key];
		to_udm_object(j, sub);
		return;
	}
	auto type = pragma::gui::get_json_udm_type(j);
	udm::visit(type, [&e, &key, &j](auto tag) {
		using T = decltype(tag)::type;
		if constexpr(pragma::gui::is_json_type<T>)
			e[key] = pragma::gui::get_value<T>(j);
	});
}

void to_udm_object(const glz::generic_u64 &j, udm::LinkedPropertyWrapper e)
{
	auto &o = j.get_object();
	for(auto &[key, val] : o)
		to_udm_data(key, val, e);
}

void pragma::gui::Style::ToUdmData(udm::PropertyWrapper &udmData) const
{
	for(auto &[name, prop] : propertyMap->properties)
		to_udm_data(name, prop, udmData["properties"]);
	for(auto &[name, child] : descendants) {
		auto udmChild = udmData["descendants"][name];
		child.ToUdmData(udmChild);
	}
	for(auto &[name, decorator] : decorators) {
		auto udmDecorator = udmData["decorators"][name];
		decorator.ToUdmData(udmDecorator);
	}
}

pragma::gui::ConfigSkin::ConfigSkin() : WISkin {}, m_baseJsonSkin {std::make_unique<JsonSkinBase>()} {}
void pragma::gui::ConfigSkin::Initialize(types::WIBase &el)
{
	WISkin::Initialize(el);

	auto style = ComputeStyle(el);
	if(!style)
		return;
	Initialize(el, *style);

	WGUI::GetInstance().GetAnimator().MarkStyleChange();
}
void pragma::gui::ConfigSkin::Release(types::WIBase &el)
{
	WISkin::Release(el);
	m_baseJsonSkin->ClearCache(el);
	WGUI::GetInstance().GetAnimator().Cancel(el);
}
void pragma::gui::ConfigSkin::Initialize(types::WIBase &el, Style &style)
{
	ApplyStyle(el, style);
	if(!style.propertyMap->hasStateDescendants)
		return;

	// This style has a descendant definition for a state (e.g. on hover -> style a descendant).
	// These need to be handled separately.
	std::function<void(types::WIBase &)> restyle = [this, &restyle](types::WIBase &parent) {
		for(auto &hChild : *parent.GetChildren()) {
			if(!hChild.IsValid())
				continue;
			auto &child = *hChild;
			if(auto childStyle = ComputeStyle(child); childStyle)
				ApplyStyle(child, *childStyle);
			restyle(child);
		}
	};
	restyle(el);
}
std::optional<pragma::gui::Style> pragma::gui::ConfigSkin::ComputeStyle(types::WIBase &el) const { return m_baseJsonSkin->ComputeStyle(el); }
udm::Element *pragma::gui::ConfigSkin::GetCacheData(types::WIBase &el, bool init) const { return m_baseJsonSkin->GetCacheData(el, init); }
void pragma::gui::ConfigSkin::Initialize(StyleProperty &rootStyle, const udm::PropertyWrapper &data) {}
std::expected<void, std::string> pragma::gui::ConfigSkin::LoadJson(ufile::IFile &f)
{
	glz::generic_u64 json {};
	auto buffer = f.ReadString();
	auto fileName = f.GetFileName();
	auto ec = glz::read_file_jsonc(json, fileName ? *fileName : "unknown", buffer);
	if(ec)
		return std::unexpected {glz::format_error(ec, buffer)};
	StyleProperty styleProp {{}, &json};
	Load(styleProp);
	auto prop = udm::Property::Create<udm::Element>();
	styleProp.ToUdmData(udm::PropertyWrapper {*prop});
	m_udmData = prop;
	Initialize(styleProp, udm::PropertyWrapper {*m_udmData});
	return {};
}
static void to_json_object(const udm::PropertyWrapper &prop, glz::generic_u64 &j);

template<typename T>
concept is_json_compatible_udm_type = (udm::is_numeric_type(udm::type_to_enum<T>()) || std::is_same_v<T, udm::String> || std::is_same_v<T, udm::Nil>) && !std::is_same_v<T, udm::Half>;
static void to_json_data(std::string_view key, const udm::PropertyWrapper &e, glz::generic_u64 &j)
{
	auto sub = e[key];
	auto type = sub.GetType();
	if(udm::is_array_type(type)) {
		auto &a = sub.GetValue<udm::Array>();
		auto n = a.GetSize();
		if(n == 0)
			return;
		auto &arr_j = j.get_object()[key];
		arr_j = glz::generic_u64::array_t {};
		auto &arr = arr_j.get<glz::generic_u64::array_t>();
		arr.reserve(n);
		udm::visit(a.GetValueType(), [n, &a, &arr](auto tag) {
			using T = decltype(tag)::type;
			if constexpr(is_json_compatible_udm_type<T>) {
				if constexpr(std::is_same_v<T, udm::Nil>) {
					for(size_t i = 0; i < n; ++i)
						arr.emplace_back(nullptr);
				}
				else {
					for(size_t i = 0; i < n; ++i)
						arr.emplace_back(a.GetValue<T>(i));
				}
			}
		});
		return;
	}
	else if(type == udm::Type::Element) {
		auto &sub_j = (j.get_object()[key] = glz::ordered_small_map<glz::generic_u64> {});
		to_json_object(sub, sub_j);
		return;
	}
	else if(type == udm::Type::Nil) {
		j.get_object()[key] = nullptr;
		return;
	}

	udm::visit(type, [&j, &key, &sub](auto tag) {
		using T = decltype(tag)::type;
		if constexpr(is_json_compatible_udm_type<T>)
			j.get_object()[key] = sub.GetValue<T>();
	});
}

void to_json_object(const udm::PropertyWrapper &e, glz::generic_u64 &j)
{
	udm::LinkedPropertyWrapper lp {e};
	for(auto &[key, child] : lp.ElIt())
		to_json_data(key, e, j);
}
std::expected<void, std::string> pragma::gui::ConfigSkin::LoadUdm(std::unique_ptr<ufile::IFile> &&f)
{
	std::shared_ptr<udm::Data> data;
	try {
		data = udm::Data::Load(std::move(f));
	}
	catch(const udm::Exception &e) {
		return std::unexpected {e.what()};
	}

	auto root = data->GetAssetData().GetData();
	udm::PropertyWrapper prop {root};
	glz::generic_u64 j = glz::ordered_small_map<glz::generic_u64> {};
	to_json_data("root", prop, j);

	StyleProperty styleProp {{}, &j["root"]};
	Load(styleProp);
	m_udmData = data->GetRootProperty();

	Initialize(styleProp, udm::PropertyWrapper {*m_udmData}["assetData"]["root"]);
	return {};
}
const std::unordered_map<pragma::util::GString, pragma::gui::ConfigSkin::StyleClassState> &pragma::gui::ConfigSkin::GetStyleClassStates() const { return m_baseJsonSkin->GetStyleClassStates(); }
void pragma::gui::ConfigSkin::Load(StyleProperty &styleProp)
{
	JsonSkinBase::Settings settings {*static_cast<const glz::generic_u64 *>(styleProp.property)};
	m_baseJsonSkin->Load(settings);
}

pragma::gui::JsonSkinBase::JsonSkinBase() {}

static void merge_json_object(const glz::generic_u64 &j0, glz::generic_u64 &j1)
{
	if(!j0.is_object() || !j1.is_object())
		return;
	auto &o0 = j0.get_object();
	auto &o1 = j1.get_object();
	for(auto &[key, val0] : o0) {
		if(val0.is_object() && o1.contains(key) && o1[key].is_object()) {
			merge_json_object(val0, o1[key]);
			continue;
		}
		o1[key] = val0;
	}
}

static void resolve_property(const std::unordered_map<std::string, glz::generic_u64> &constants, glz::generic_u64 &val)
{
	if(val.is_string()) {
		auto strVal = val.get<std::string>();
		if(!strVal.empty() && strVal[0] == '$') {
			auto varName = strVal.substr(1);
			auto it = constants.find(varName);
			if(it != constants.end())
				val = it->second;
		}
	}
	else if(val.is_object()) {
		for(auto &[key, child] : val.get_object())
			resolve_property(constants, child);
	}
	else if(val.is_array()) {
		for(auto &child : val.get_array())
			resolve_property(constants, child);
	}
}

static const glz::generic_u64 *resolve_material_inheritance(const pragma::gui::JsonMaterialMap &raw, const std::string &name, pragma::gui::JsonMaterialMap &resolved, std::unordered_set<std::string> &visiting)
{
	if(auto it = resolved.find(name); it != resolved.end())
		return &it->second;
	auto itRaw = raw.find(name);
	if(itRaw == raw.end() || !itRaw->second.is_object())
		return nullptr;
	if(!visiting.insert(name).second)
		return nullptr; // inherited from multiple times

	auto mat = itRaw->second;
	if(mat.contains("inherits") && mat["inherits"].is_string()) {
		auto baseName = mat["inherits"].get_string();
		if(auto *base = resolve_material_inheritance(raw, baseName, resolved, visiting)) {
			auto merged = *base;
			merge_json_object(mat, merged);
			mat = std::move(merged);
		}
	}
	visiting.erase(name);
	return &resolved.emplace(name, std::move(mat)).first->second;
}

void pragma::gui::JsonSkinBase::ParseMaterials(const glz::generic_u64 &theme)
{
	if(!theme.contains("materials") || !theme["materials"].is_object())
		return;
	for(const auto &[key, val] : theme["materials"].get_object())
		m_rawMaterials[key] = val;
}

pragma::gui::JsonMaterialMap pragma::gui::JsonSkinBase::ResolveMaterials() const
{
	JsonMaterialMap resolved;
	std::unordered_set<std::string> visiting;
	for(const auto &[key, mat] : m_rawMaterials)
		resolve_material_inheritance(m_rawMaterials, key, resolved, visiting);
	for(auto &[key, mat] : resolved)
		resolve_property(m_constants, mat); // m_constants must already be resolved
	return resolved;
}

static std::string get_material_identifier(std::string_view id) { return "__gui_" + pragma::string::get_lower(std::string {id}); }
void pragma::gui::JsonSkinBase::Load(Settings &settings)
{
	auto &j = settings.jsonData;
	ConfigSkin *baseSkin = nullptr;

	// Note: Make sure to skip these in "ParseClass" when adding new root blocks
	if(j.contains("theme")) {
		auto theme = j["theme"];
		if(theme.contains("inherits")) {
			auto inherits = theme["inherits"];
			if(inherits.is_string()) {
				auto baseTheme = inherits.get_string();
				auto *skin = WGUI::GetInstance().GetSkin(baseTheme);
				if(!skin)
					skin = WGUI::GetInstance().LoadSkin(baseTheme);
				baseSkin = dynamic_cast<ConfigSkin *>(skin);
			}
		}
		ParseConstants(theme);
		ParseMaterials(theme);
	}

	ParseClass(j, m_rootClass, true);

	if(baseSkin) {
		auto *baseJsonSkin = baseSkin->GetBaseJsonSkin();
		for(const auto &[k, v] : baseJsonSkin->m_rawConstants)
			m_rawConstants.insert({k, v}); // Does not overwrite

		if(baseJsonSkin->m_unresolvedRootClass)
			MergeBaseSkin(*baseJsonSkin->m_unresolvedRootClass, m_rootClass);

		for(const auto &[key, baseMat] : baseJsonSkin->m_rawMaterials) {
			auto it = m_rawMaterials.find(key);
			if(it == m_rawMaterials.end()) {
				m_rawMaterials.insert({key, baseMat});
				continue;
			}

			// Both themes define this material, we need to merge
			if(!baseMat.is_object() || !it->second.is_object())
				continue;
			auto merged = baseMat;
			merge_json_object(it->second, merged);
			it->second = std::move(merged);
		}
	}

	for(const auto &[key, mat] : m_rawMaterials)
		m_rawConstants[key] = get_material_identifier(key);

	ResolveConstants();

	ResolveMixins(m_rootClass, m_rootClass);
	m_unresolvedRootClass.reset(m_rootClass.Copy());

	ResolveVariables(m_rootClass);
	GenerateMaterials(ResolveMaterials());
}

udm::Element *pragma::gui::JsonSkinBase::GetCacheData(types::WIBase &el, bool init) const
{
	auto it = m_cacheData.find(&el);
	if(it != m_cacheData.end())
		return &it->second->GetValue<udm::Element>();
	if(!init)
		return nullptr;
	auto p = udm::Property::Create<udm::Element>();
	m_cacheData.insert(std::make_pair(&el, p));
	return &p->GetValue<udm::Element>();
}

void pragma::gui::JsonSkinBase::ParseConstants(const glz::generic_u64 &j)
{
	if(j.contains("constants") && j["constants"].is_object()) {
		for(const auto &[key, val] : j["constants"].get_object())
			m_rawConstants[key] = val;
	}
}

void pragma::gui::JsonSkinBase::ResolveConstants()
{
	m_constants = m_rawConstants;
	for(auto &[key, val] : m_constants)
		resolve_property(m_constants, val);
}

void pragma::gui::JsonSkinBase::GenerateMaterials(const JsonMaterialMap &materials)
{
	m_materials.clear();
	for(const auto &[key, val] : materials) {
		auto materialName = get_material_identifier(key);
		auto udmData = udm::Data::Create();
		auto assetData = udmData->GetAssetData();
		udm::LinkedPropertyWrapper prop {*assetData};
		prop = prop["wguitextured"];
		to_udm_object(val, prop);

		std::string err;
		auto mat = WGUI::GetInstance().GetMaterialManager().CreateMaterial(assetData, err, materialName);
		if(!mat)
			WGUI::GetInstance().Log(std::format("Failed to create material '{}': {}", key, err), util::LogSeverity::Error);
		else
			m_materials[key] = mat;
	}
}

void pragma::gui::JsonSkinBase::ParseClass(const glz::generic_u64 &j, JsonSkinClass &outClass, bool rootLevel)
{
	if(!j.is_object())
		return;

	if(rootLevel) {
		for(const auto &[key, value] : j.get_object()) {
			if(key == "theme")
				continue; // Already handled
			if(value.is_object()) {
				std::vector<std::string> classes;
				string::explode(key, " ", classes);
				auto *targetClass = &outClass;
				for(auto &classNameWithAttrs : classes) {
					auto colon = classNameWithAttrs.find(':');
					std::string_view className = classNameWithAttrs;
					if(colon != std::string::npos)
						className = className.substr(0, colon);

					auto addClass = [](string::StringMap<std::unique_ptr<JsonSkinClass>> &map, std::string_view className) -> JsonSkinClass * {
						auto it = map.find(className);
						if(it == map.end())
							it = map.insert(std::make_pair(className, std::make_unique<JsonSkinClass>())).first;
						return it->second.get();
					};
					targetClass = addClass(targetClass->descendants, className);

					if(colon != std::string::npos) {
						std::vector<std::string> args;
						string::explode(classNameWithAttrs, ":", args);
						args.erase(args.begin());
						auto isDecorator = false;
						while(!args.empty()) {
							auto &arg = args.front();
							if(arg.empty())
								isDecorator = true;
							else if(isDecorator) {
								isDecorator = false;
								targetClass = addClass(targetClass->decorators, arg);
							}
							else
								targetClass = addClass(targetClass->states, arg);
							args.erase(args.begin());
						}
					}
				}

				ParseClass(value, *targetClass);
			}
		}
		return;
	}

	for(const auto &[key, value] : j.get_object()) {
		if(key == "inherits") {
			if(value.is_string())
				outClass.inherits.push_back(value.get<std::string>());
			else if(value.is_array()) {
				for(const auto &val : value.get_array()) {
					if(val.is_string())
						outClass.inherits.push_back(val.get<std::string>());
				}
			}
		}
		else if(key == "states") {
			if(value.is_object()) {
				for(const auto &[stateKey, stateVal] : value.get_object()) {
					outClass.states[stateKey] = std::make_unique<JsonSkinClass>();
					ParseClass(stateVal, *outClass.states[stateKey]);
				}
			}
		}
		else if(key == "decorators") {
			if(value.is_object()) {
				for(const auto &[decKey, decVal] : value.get_object()) {
					outClass.decorators[decKey] = std::make_unique<JsonSkinClass>();
					ParseClass(decVal, *outClass.decorators[decKey]);
				}
			}
		}
		else if(key == "descendants") {
			if(value.is_object()) {
				for(const auto &[key, child] : value.get_object()) {
					outClass.descendants[key] = std::make_unique<JsonSkinClass>();
					ParseClass(child, *outClass.descendants[key]);
				}
			}
		}
		else
			outClass.properties[key] = value;
	}
}

void pragma::gui::JsonSkinBase::ResolveVariables(string::StringMap<glz::generic_u64> &properties)
{
	for(auto &[key, val] : properties)
		resolve_property(m_constants, val);
}

void pragma::gui::JsonSkinBase::ResolveVariables(JsonSkinClass &cl)
{
	ResolveVariables(cl.properties);

	for(auto &[key, child] : cl.descendants)
		ResolveVariables(*child);
	for(auto &[key, state] : cl.states)
		ResolveVariables(*state);
	for(auto &[key, decorator] : cl.decorators)
		ResolveVariables(*decorator);
}

void pragma::gui::JsonSkinBase::ResolveMixins(JsonSkinClass &target, const JsonSkinClass &root)
{
	for(const std::string &baseName : target.inherits) {
		auto it = root.descendants.find(baseName);
		if(it != root.descendants.end())
			target.MergeFrom(*it->second);
	}

	for(auto &[key, child] : target.descendants)
		ResolveMixins(*child, root);
	for(auto &[key, state] : target.states)
		ResolveMixins(*state, root);
	for(auto &[key, decorator] : target.decorators)
		ResolveMixins(*decorator, root);
}

void pragma::gui::JsonSkinBase::MergeBaseSkin(const JsonSkinClass &baseRoot, JsonSkinClass &cl) { cl.MergeFrom(baseRoot); }

namespace pragma::gui {
	struct SkinContext {
		JsonSkinClass *skinClass;
		int specificity;

		// Sort by specificity
		bool operator<(const SkinContext &other) const { return specificity < other.specificity; }
	};
	JsonSkinClass *find_skin_class(std::string_view className, const string::StringMap<std::unique_ptr<JsonSkinClass>> &classes)
	{
		auto it = classes.find(className);
		return (it != classes.end()) ? it->second.get() : nullptr;
	}
	void find_skin_classes(types::WIBase *el, const string::StringMap<std::unique_ptr<JsonSkinClass>> &classes, std::vector<SkinContext> &outClasses, std::unordered_map<pragma::util::GString, pragma::gui::ConfigSkin::StyleClassState> &styleClassStates, int baseSpecificity = 0)
	{
		// By Class (specificity = 1)
		auto className = el->GetClass();
		if(!className.empty()) {
			auto *cl = find_skin_class(className, classes);
			if(cl != nullptr)
				outClasses.push_back({cl, baseSpecificity + 1});
		}

		// Style Classes (specificity = 10)
		auto &styleClasses = el->GetStyleClasses();
		for(auto &styleClass : styleClasses) {
			auto *cl = find_skin_class("." + std::string {styleClass}, classes);
			if(cl != nullptr) {
				outClasses.push_back({cl, baseSpecificity + 10});
				styleClassStates[styleClass] = ConfigSkin::StyleClassState::Found;
			}
			else if(auto it = styleClassStates.find(styleClass); it == styleClassStates.end())
				styleClassStates[styleClass] = ConfigSkin::StyleClassState::NotFound;
		}

		// By element name (specificity = 100)
		auto &name = el->GetName();
		if(!name.empty()) {
			auto *cl = find_skin_class("#" + name, classes);
			if(cl != nullptr)
				outClasses.push_back({cl, baseSpecificity + 100});
		}
	}
}

static std::string_view get_state_name(pragma::gui::ElementStateFlags state)
{
	switch(state) {
	case pragma::gui::ElementStateFlags::Hover:
		return "hover";
	case pragma::gui::ElementStateFlags::Pressed:
		return "pressed";
	case pragma::gui::ElementStateFlags::Focused:
		return "focused";

	case pragma::gui::ElementStateFlags::Disabled:
		return "disabled";
	case pragma::gui::ElementStateFlags::Selected:
		return "selected";
	case pragma::gui::ElementStateFlags::Checked:
		return "checked";
	case pragma::gui::ElementStateFlags::Error:
		return "error";
	}

	static_assert(pragma::math::to_integral(pragma::gui::ElementStateFlags::Last) == 64, "Update this switch-case when new states are added.");
	return "";
}

static std::vector<std::string_view> get_active_state_names(pragma::gui::types::WIBase &el)
{
	std::vector<std::string_view> states;
	if(el.GetElementStateFlags() == pragma::gui::ElementStateFlags::None)
		return states;
	auto flag = pragma::gui::ElementStateFlags::First;
	while(pragma::math::to_integral(flag) <= pragma::math::to_integral(pragma::gui::ElementStateFlags::Last)) {
		if(el.IsElementStateEnabled(flag)) {
			auto name = get_state_name(flag);
			if(!name.empty())
				states.push_back(name);
		}
		flag = static_cast<pragma::gui::ElementStateFlags>(pragma::math::to_integral(flag) << 1);
	}
	return states;
}

static void collect_active_states(const pragma::gui::JsonSkinClass &cl, const std::vector<std::string_view> &currentStates, std::vector<std::string_view> &consumed, std::vector<std::pair<pragma::gui::JsonSkinClass *, size_t>> &outStates)
{
	for(auto stateName : currentStates) {
		if(std::find(consumed.begin(), consumed.end(), stateName) != consumed.end())
			continue;
		auto it = cl.states.find(stateName);
		if(it == cl.states.end())
			continue;
		auto *state = it->second.get();
		outStates.emplace_back(state, consumed.size() + 1); // depth = number of combined states
		consumed.push_back(stateName);
		collect_active_states(*state, currentStates, consumed, outStates);
		consumed.pop_back();
	}
}

static void update_styled_states_mask(const pragma::gui::JsonSkinClass &cl, pragma::gui::ElementStateFlags &mask)
{
	if(cl.states.empty())
		return;
	auto flag = pragma::gui::ElementStateFlags::First;
	while(pragma::math::to_integral(flag) <= pragma::math::to_integral(pragma::gui::ElementStateFlags::Last)) {
		auto sName = get_state_name(flag);
		if(!sName.empty()) {
			auto it = cl.states.find(sName);
			if(it != cl.states.end()) {
				mask |= flag;
				update_styled_states_mask(*it->second, mask); // nested combinations
			}
		}
		flag = static_cast<pragma::gui::ElementStateFlags>(pragma::math::to_integral(flag) << 1);
	}
}

static bool has_state_descendants(const pragma::gui::JsonSkinClass &cl)
{
	for(auto &[name, state] : cl.states) {
		if(!state->descendants.empty() || has_state_descendants(*state))
			return true;
	}
	return false;
}

std::optional<pragma::gui::Style> pragma::gui::JsonSkinBase::ComputeStyle(types::WIBase &el) const
{
	std::vector<types::WIBase *> els;
	auto *parent = &el;
	while(parent != nullptr) {
		els.push_back(parent);
		parent = parent->GetParent();
	}

	// Initialize the root with 0 specificity
	std::vector<SkinContext> classes = {{const_cast<JsonSkinClass *>(&m_rootClass), 0}};
	for(auto &el_iter : els | std::views::reverse) {
		auto numClasses = classes.size();
		for(size_t i = 0; i < numClasses; ++i) // Note: Loop modifies 'classes'
			find_skin_classes(el_iter, classes[i].skinClass->descendants, classes, m_styleClassStates, classes[i].specificity);

		if(el_iter == &el)
			continue;
		auto ancestorStates = get_active_state_names(*el_iter);
		if(ancestorStates.empty())
			continue;
		auto numMatched = classes.size();
		for(auto i = numClasses; i < numMatched; ++i) {
			std::vector<std::string_view> consumed;
			std::vector<std::pair<JsonSkinClass *, size_t>> matches;
			collect_active_states(*classes[i].skinClass, ancestorStates, consumed, matches);
			for(auto &[state, depth] : matches)
				classes.push_back({state, classes[i].specificity});
		}
	}

	std::vector<SkinContext> elClassesContexts;
	for(auto &c : classes)
		find_skin_classes(&el, c.skinClass->descendants, elClassesContexts, m_styleClassStates, c.specificity);

	// Sort rules by specificity
	std::stable_sort(elClassesContexts.begin(), elClassesContexts.end());

	// To list
	std::vector<JsonSkinClass *> elClasses;
	elClasses.reserve(elClassesContexts.size());
	for(auto &c : elClassesContexts)
		elClasses.push_back(c.skinClass);

	auto styledStatesMask = ElementStateFlags::None;
	if(elClasses.empty()) {
		el.SetStyledStatesMask(styledStatesMask);
		return {};
	}

	for(auto *cl : elClasses)
		update_styled_states_mask(*cl, styledStatesMask);
	el.SetStyledStatesMask(styledStatesMask);

	std::vector<std::string_view> currentStates;
	auto elementStateFlags = el.GetElementStateFlags();
	if(elementStateFlags != ElementStateFlags::None) {
		auto flag = ElementStateFlags::First;
		while(math::to_integral(flag) <= math::to_integral(ElementStateFlags::Last)) {
			if(el.IsElementStateEnabled(flag))
				currentStates.push_back(get_state_name(flag));

			flag = static_cast<ElementStateFlags>(math::to_integral(flag) << 1);
		}
	}

	Style style;
	for(auto *cl : elClasses) {
		if(has_state_descendants(*cl))
			style.propertyMap->hasStateDescendants = true;
		// Base properties
		for(const auto &[name, prop] : cl->properties)
			style.propertyMap->properties[name] = prop;

		// Property overrides from active state (e.g. hover)
		std::vector<JsonSkinClass *> activeStates;
		if(!currentStates.empty()) {
			std::vector<std::pair<JsonSkinClass *, size_t>> matches;
			std::vector<std::string_view> consumed;
			collect_active_states(*cl, currentStates, consumed, matches);

			// More combined states = more specific
			std::stable_sort(matches.begin(), matches.end(), [](const auto &a, const auto &b) { return a.second < b.second; });

			for(auto &[state, depth] : matches) {
				activeStates.push_back(state);
				for(const auto &[name, prop] : state->properties)
					style.propertyMap->properties[name] = prop;
			}
		}

		auto mergeSubItems = [](const auto &baseMap, const std::vector<JsonSkinClass *> &activeStates, bool descendants, string::OrderedStringMap<Style> &targetMap) {
			// Base properties
			for(const auto &[name, baseItem] : baseMap) {
				auto &targetItem = targetMap[name];
				for(const auto &[pName, pVal] : baseItem->properties)
					targetItem.propertyMap->properties[pName] = pVal;
			}

			// Apply states
			for(auto &activeState : activeStates) {
				auto &stateMap = descendants ? activeState->descendants : activeState->decorators;
				for(const auto &[name, stateItem] : stateMap) {
					auto &targetItem = targetMap[name];
					for(const auto &[pName, pVal] : stateItem->properties)
						targetItem.propertyMap->properties[pName] = pVal;
				}
			}
		};

		mergeSubItems(cl->descendants, activeStates, true, style.descendants);
		mergeSubItems(cl->decorators, activeStates, false, style.decorators);
	}
	return style;
}

static void log_invalid_property(const glz::generic_u64 &prop, std::string_view propertyName)
{
	auto expected = prop.dump();
	std::string propertyValue;
	if(expected)
		propertyValue = expected.value();
	else
		propertyValue = expected.error().custom_error_message;
	pragma::gui::WGUI::GetInstance().Log(std::format("Invalid value for style property '{}': {}", propertyName, propertyValue), pragma::util::LogSeverity::Warning);
}

void pragma::gui::StyleProperty::LogInvalid() const { log_invalid_property(get_json_data(property), name); }

std::array<int32_t, 4> pragma::gui::StyleProperty::UnpackSpacing() const
{
	std::array<int32_t, 4> result {0, 0, 0, 0};
	if(auto a = GetArrayValues<udm::Int32>(); a) {
		for(size_t i = 0; i < math::min(a->size(), static_cast<size_t>(4)); ++i)
			result[i] = (*a)[i];
	}
	else if(auto n = GetValue<udm::Int32>(); n) {
		for(auto &v : result)
			v = *n;
	}
	else
		LogInvalid();
	return result;
}

static std::optional<Color> string_to_color(std::string_view strColor)
{
	if(strColor.empty() || strColor.front() != '#')
		return {};
	return Color::CreateFromHexColor(std::string {strColor.substr(1)});
}

std::optional<Color> pragma::gui::StyleProperty::GetColor() const
{
	if(auto colorStr = GetValue<udm::String>(); colorStr) {
		auto color = string_to_color(*colorStr);
		if(color)
			return color;
	}
	else if(auto a = GetArrayValues<udm::UInt8>(); a) {
		std::array<uint8_t, 4> color {255, 255, 255, 255};
		for(size_t i = 0; i < pragma::math::min(a->size(), static_cast<size_t>(4)); ++i)
			color[i] = (*a)[i];
		return Color {color[0], color[1], color[2], color[3]};
	}
	LogInvalid();
	return {};
}

std::optional<pragma::gui::StyleProperty> pragma::gui::StyleProperty::FindProperty(std::string_view name) const
{
	auto &j = get_json_data(property);
	if(!j.is_object())
		return {};
	auto &o = j.get_object();
	auto it = o.find(name);
	if(it == o.end())
		return {};
	return StyleProperty {name, &it->second};
}

void pragma::gui::StyleProperty::ToUdmData(const udm::PropertyWrapper &udmData) const { to_udm_object(*static_cast<const glz::generic_u64 *>(property), udmData); }

std::string pragma::gui::StyleProperty::DumpToString() const
{
	std::string propStr;
	glz::write_json(get_json_data(property), propStr);
	return propStr;
}

std::optional<std::vector<pragma::gui::StyleProperty>> pragma::gui::StyleProperty::GetArrayProperties() const
{
	auto &j = get_json_data(property);
	if(!j.is_array())
		return {};
	auto &a = j.get_array();
	std::vector<StyleProperty> childProps {};
	childProps.reserve(a.size());
	for(auto &child : a)
		childProps.push_back({{}, &child});
	return childProps;
}
std::optional<std::vector<pragma::gui::StyleProperty>> pragma::gui::StyleProperty::GetArrayProperties(std::string_view name) const
{
	auto childProp = FindProperty(name);
	if(!childProp)
		return {};
	return childProp->GetArrayProperties();
}

static std::optional<pragma::gui::Alignment> to_alignment_enum(std::string_view alignmentStr)
{
	using namespace pragma::string::string_switch;
	switch(hash(alignmentStr)) {
	case "none"_:
		return pragma::gui::Alignment::None;
	case "start"_:
		return pragma::gui::Alignment::Start;
	case "center"_:
		return pragma::gui::Alignment::Center;
	case "end"_:
		return pragma::gui::Alignment::End;
	case "fill"_:
		return pragma::gui::Alignment::Fill;
	}
	return {};
}

static std::optional<pragma::platform::Cursor::Shape> to_cursor_enum(std::string_view cursorStr)
{
	using namespace pragma::string::string_switch;
	switch(hash(cursorStr)) {
	case "hidden"_:
		return pragma::platform::Cursor::Shape::Hidden;
	case "arrow"_:
		return pragma::platform::Cursor::Shape::Arrow;
	case "ibeam"_:
		return pragma::platform::Cursor::Shape::IBeam;
	case "crosshair"_:
		return pragma::platform::Cursor::Shape::Crosshair;
	case "hand"_:
		return pragma::platform::Cursor::Shape::Hand;
	case "hresize"_:
		return pragma::platform::Cursor::Shape::HResize;
	case "vresize"_:
		return pragma::platform::Cursor::Shape::VResize;
	}
	return {};
}

static bool is_match(pragma::gui::types::WIBase &child, std::string_view matchName)
{
	if(child.HasStyleClass(matchName))
		return true;
	auto &childName = child.GetName();
	if(childName == matchName)
		return true;
	auto childClass = child.GetClass();
	return pragma::string::compare<std::string_view>(childClass.str, matchName, false);
}

static void collect_descendants(pragma::gui::types::WIBase &currentParent, std::string_view matchName, bool isDirectOnly, std::vector<pragma::gui::types::WIBase *> &results)
{
	auto &descendants = *currentParent.GetChildren();
	for(auto &hChild : descendants) {
		if(!hChild.IsValid())
			continue;
		auto &child = *hChild;
		if(is_match(child, matchName)) {
			if(results.size() == results.capacity())
				results.reserve(results.size() * 2 + 10);
			results.push_back(&child);
		}
		if(!isDirectOnly)
			collect_descendants(child, matchName, isDirectOnly, results);
	}
}

static std::vector<pragma::gui::types::WIBase *> find_matching_descendants(pragma::gui::types::WIBase &parent, std::string_view selector)
{
	auto isDirectOnly = false;
	std::string matchName {selector};

	// ">" can be used to target direct child only
	if(!matchName.empty() && matchName.front() == '>') {
		isDirectOnly = true;
		// Strip '>' and trim
		matchName.erase(matchName.begin());
		pragma::string::remove_whitespace(matchName);
	}

	std::vector<pragma::gui::types::WIBase *> results;
	collect_descendants(parent, matchName, isDirectOnly, results);
	return results;
}

struct DimensionInfo {
	enum class Type : uint8_t { Undefined = 0, Value, Percentage, Auto };
	float value = 0.f;
	Type type = Type::Undefined;
};

static DimensionInfo parse_dimension(const pragma::gui::StyleProperty &prop)
{
	if(auto str = prop.GetValue<udm::String>(); str) {
		if(*str == "auto")
			return {{}, DimensionInfo::Type::Auto};
		if(!str->empty() && str->back() == '%') {
			auto pc = str->substr(0, str->length() - 1);
			return {pragma::string::to_int(pc) / 100.f, DimensionInfo::Type::Percentage};
		}
		return {pragma::string::to_int(*str), DimensionInfo::Type::Value};
	}
	if(auto val = prop.GetValue<udm::Int32>(); val)
		return {*val, DimensionInfo::Type::Value};
	return {0, DimensionInfo::Type::Undefined};
}

static void apply_dimensions(pragma::gui::types::WIBase &el, const pragma::gui::Style &style)
{
	DimensionInfo x {};
	if(auto xprop = style.FindProperty("x"); xprop)
		x = parse_dimension(*xprop);
	DimensionInfo y {};
	if(auto yprop = style.FindProperty("y"); yprop)
		y = parse_dimension(*yprop);
	DimensionInfo w {};
	if(auto wprop = style.FindProperty("width"); wprop)
		w = parse_dimension(*wprop);
	DimensionInfo h {};
	if(auto hprop = style.FindProperty("height"); hprop)
		h = parse_dimension(*hprop);

	auto origSize = el.GetSize();
	auto needsAnchorUpdate = false;
	auto applyDimension = [&el, &needsAnchorUpdate](pragma::gui::Axis axis, const DimensionInfo &pos, const DimensionInfo &size, pragma::gui::Anchor::Edge edge0, pragma::gui::Anchor::Edge edge1) {
		if(pos.type == DimensionInfo::Type::Percentage) {
			el.ApplyDimensionPos(axis, 0);
			el.SetAnchor(edge0, pos.value);
			el.SetAnchorEdgeEnabled(edge0, true);
			el.SetAnchorOffset(edge0, 0.f);
			needsAnchorUpdate = true;
		}
		else if(pos.type == DimensionInfo::Type::Value)
			el.ApplyDimensionPos(axis, pos.value);

		if(size.type == DimensionInfo::Type::Percentage) {
			// To make % width work dynamically, we need a left anchor to base the right anchor on
			float baseStart = 0.f;
			if(pos.type == DimensionInfo::Type::Percentage)
				baseStart = pos.value;
			const float offset = (pos.type == DimensionInfo::Type::Value) ? pos.value : 0.f;

			auto *parent = el.GetParent();
			if(parent)
				el.ApplyDimensionSize(axis, pragma::math::round(parent->GetDimensionSize(axis) * size.value));

			if(pos.type != DimensionInfo::Type::Percentage) {
				el.SetAnchor(edge0, baseStart);
				el.SetAnchorEdgeEnabled(edge0, true);
			}
			// Set Right anchor dynamically
			el.SetAnchor(edge1, baseStart + size.value);
			el.SetAnchorEdgeEnabled(edge1, true);

			el.SetAnchorOffset(edge0, offset);
			el.SetAnchorOffset(edge1, offset);
			needsAnchorUpdate = true;
		}
		else if(size.type == DimensionInfo::Type::Value)
			el.ApplyDimensionSize(axis, size.value);
	};
	applyDimension(pragma::gui::Axis::X, x, w, pragma::gui::Anchor::Edge::Left, pragma::gui::Anchor::Edge::Right);
	applyDimension(pragma::gui::Axis::Y, y, h, pragma::gui::Anchor::Edge::Top, pragma::gui::Anchor::Edge::Bottom);

	if(needsAnchorUpdate)
		el.UpdateAnchorTransform();

	auto wIsAuto = (w.type == DimensionInfo::Type::Auto);
	auto hIsAuto = (h.type == DimensionInfo::Type::Auto);
	if(wIsAuto != hIsAuto) {
		auto aspectRatio = (origSize.y > 0) ? (origSize.x / static_cast<float>(origSize.y)) : 0.f;
		if(wIsAuto) {
			auto w = el.GetHeight() * aspectRatio;
			el.ApplyWidth(w);
		}
		else {
			auto h = (aspectRatio > 0.0001f) ? (el.GetWidth() / aspectRatio) : 0.f;
			el.ApplyHeight(h);
		}
	}

	if(auto tp = style.FindProperty("translate"); tp) {
		if(auto v = tp->GetArrayValues<udm::Float>(); v && v->size() == 2)
			pragma::gui::WGUI::GetInstance().GetAnimator().SetStyleValue(el, el, pragma::gui::AnimProperty::Translate, Vector2 {(*v)[0], (*v)[1]});
		else
			tp->LogInvalid();
	}
}

struct AlignInfo {
	struct EdgeInfo {
		std::string_view identifier;
		std::string_view marginIdentifier;
		pragma::gui::Anchor::Edge edge;
	};
	EdgeInfo start;
	EdgeInfo end;
	std::string_view offsetIdentifier;
	bool horizontal;
};

static void apply_anchor_align(pragma::gui::types::WIBase &el, const pragma::gui::Style &style, const AlignInfo &alignInfo, const std::string &alignValue, bool marginHandled)
{
	auto &start = alignInfo.start;
	auto &end = alignInfo.end;

	std::optional<int32_t> marginStart {};
	std::optional<int32_t> marginEnd {};
	if(marginHandled) {
		marginStart = 0;
		marginEnd = 0;
	}
	else {
		marginStart = style.GetPropertyValue<udm::Int32>(start.marginIdentifier);
		marginEnd = style.GetPropertyValue<udm::Int32>(end.marginIdentifier);
	}

	if(alignValue == start.identifier) {
		el.SetAnchor(start.edge, 0.f);
		el.SetAnchor(end.edge, 0.f);
		el.SetAnchorEdgeEnabled(start.edge, true);
		el.SetAnchorOffset(start.edge, marginStart ? *marginStart : 0);
	}
	else if(alignValue == end.identifier) {
		el.SetAnchor(start.edge, 1.f);
		el.SetAnchor(end.edge, 1.f);
		el.SetAnchorEdgeEnabled(end.edge, true);
		el.SetAnchorOffset(end.edge, marginEnd ? -*marginEnd : 0);
	}
	else if(alignValue == "center") {
		auto offset = style.GetPropertyValue<udm::Int32>(alignInfo.offsetIdentifier);
		if(alignInfo.horizontal)
			el.SetAnchorHorizontalCenter(offset ? *offset : 0);
		else
			el.SetAnchorVerticalCenter(offset ? *offset : 0);
	}
	else if(alignValue == "stretch") {
		el.SetAnchor(start.edge, 0.f);
		el.SetAnchor(end.edge, 1.f);
		el.SetAnchorEdgeEnabled(start.edge, true);
		el.SetAnchorEdgeEnabled(end.edge, true);
		el.SetAnchorOffset(start.edge, marginStart ? *marginStart : 0);
		el.SetAnchorOffset(end.edge, marginEnd ? -*marginEnd : 0);
	}
}

static void apply_background(pragma::gui::types::WIBase &el, const pragma::gui::Style &style)
{
	if(!style.FindProperty("background") && !style.FindProperty("backgroundColor"))
		return; // Early exit
	struct BackgroundInfo {
		std::optional<Color> color {};
		std::optional<uint8_t> alpha {};
		std::optional<udm::Int32> borderThickness {};
		std::optional<Color> borderColor {};
		std::optional<std::array<udm::Int32, 4>> cornerRadii {};
		std::optional<pragma::gui::StyleProperty> gradient {};
		std::optional<std::string> nineSliceMaterial {};

		operator bool() const { return color || alpha || borderThickness || borderColor || cornerRadii || gradient || nineSliceMaterial; }
	};
	BackgroundInfo bgInfo {};
	if(auto bgColorProp = style.FindProperty("backgroundColor"); bgColorProp)
		bgInfo.color = bgColorProp->GetColor();

	if(auto bg = style.GetPropertyValue<udm::String>("background", false); bg) {
		auto color = string_to_color(*bg);
		if(color)
			bgInfo.color = color;
		else
			style.LogInvalidProperty("background");
	}
	else if(auto background = style.FindProperty("background"); background) {
		bgInfo.borderThickness = background->GetValue<udm::Int32>("borderThickness");
		if(bgInfo.borderThickness) {
			if(auto borderColorProp = background->FindProperty("borderColor"); borderColorProp)
				bgInfo.borderColor = borderColorProp->GetColor();
		}
		if(auto cornerRadiiProp = background->FindProperty("cornerRadii"); cornerRadiiProp)
			bgInfo.cornerRadii = cornerRadiiProp->UnpackSpacing();
		if(auto colorProp = background->FindProperty("color"); colorProp)
			bgInfo.color = colorProp->GetColor();
		if(auto alphaProp = background->FindProperty("alpha"); alphaProp)
			bgInfo.alpha = alphaProp->GetValue<udm::UInt8>();
		bgInfo.gradient = background->FindProperty("gradient");
		bgInfo.nineSliceMaterial = background->GetValue<udm::String>("nineSliceMaterial");
	}

	auto *bg = el.GetFirstChildByName("skin_background");
	if(bgInfo) {
		std::string_view bgClass;
		auto simpleBackground = bgInfo.nineSliceMaterial || (!bgInfo.borderThickness && !bgInfo.cornerRadii && !bgInfo.gradient);
		if(bgInfo.nineSliceMaterial)
			bgClass = "wi9slicerect";
		else
			bgClass = simpleBackground ? "wirect" : "styled_rect";
		if(bg && pragma::string::compare(std::string_view {bg->GetClass()}, bgClass, false) == false) {
			bg->Remove();
			bg = nullptr;
		}

		if(!bg) {
			bg = pragma::gui::WGUI::GetInstance().Create(std::string {bgClass});
			if(bg) {
				bg->SetName("skin_background");
				bg->SetBackgroundElement(true);
				bg->SetParent(&el);
				bg->SetZPos(-100);
				bg->SetAlignment(pragma::gui::Alignment::Fill);
			}
		}

		if(bg) {
			bg->SetVisible(true);
			auto rgba = bgInfo.color ? bgInfo.color->ToVector4() : bg->GetColor().ToVector4();
			if(bgInfo.alpha)
				rgba.w = *bgInfo.alpha / 255.f;
			pragma::gui::WGUI::GetInstance().GetAnimator().SetStyleValue(el, *bg, pragma::gui::AnimProperty::BackgroundColor, rgba);

			if(auto *bgNineSlice = dynamic_cast<pragma::gui::types::WI9SliceRect *>(bg); bgInfo.nineSliceMaterial && bgNineSlice)
				bgNineSlice->SetMaterial(*bgInfo.nineSliceMaterial);

			if(auto *bgStyled = dynamic_cast<pragma::gui::types::StyledRect *>(bg); !simpleBackground && bgStyled) {
				if(bgInfo.borderThickness) {
					bgStyled->SetBorderThickness(*bgInfo.borderThickness);
					if(bgInfo.borderColor)
						pragma::gui::WGUI::GetInstance().GetAnimator().SetStyleValue(el, *bgStyled, pragma::gui::AnimProperty::BorderColor, bgInfo.borderColor->ToVector4());
				}

				if(bgInfo.cornerRadii) {
					auto &radii = *bgInfo.cornerRadii;
					pragma::gui::WGUI::GetInstance().GetAnimator().SetStyleValue(el, *bgStyled, pragma::gui::AnimProperty::CornerRadii, Vector4 {radii[0], radii[1], radii[2], radii[3]});
				}

				bgStyled->ClearGradient();
				if(bgInfo.gradient) {
					auto gradientType = pragma::gui::types::StyledRect::GradientType::Linear;
					if(auto gradientTypeStr = bgInfo.gradient->GetValue<udm::String>("type"); gradientTypeStr) {
						if(gradientTypeStr == "linear")
							gradientType = pragma::gui::types::StyledRect::GradientType::Linear;
						else if(gradientTypeStr == "radial")
							gradientType = pragma::gui::types::StyledRect::GradientType::Radial;
						else
							bgInfo.gradient->LogInvalid();
					}
					bgStyled->SetGradientType(gradientType);

					if(auto start = bgInfo.gradient->GetArrayValues<udm::Float>("start"); start) {
						if(start->size() == 2)
							bgStyled->SetGradientStart(::Vector2 {(*start)[0], (*start)[1]});
						else
							bgInfo.gradient->LogInvalid();
					}
					if(auto end = bgInfo.gradient->GetArrayValues<udm::Float>("end"); end) {
						if(end->size() == 2)
							bgStyled->SetGradientEnd(::Vector2 {(*end)[0], (*end)[1]});
						else
							bgInfo.gradient->LogInvalid();
					}
					if(auto stops = bgInfo.gradient->GetArrayProperties("stops"); stops) {
						std::vector<pragma::gui::types::StyledRect::ColorStop> colorStops;
						colorStops.reserve(stops->size());
						for(auto &stop : *stops) {
							auto pos = stop.GetValue<udm::Float>("pos");
							auto colorStr = stop.GetValue<udm::String>("color");
							auto color = colorStr ? string_to_color(*colorStr) : std::optional<Color> {};
							if(!pos || !color) {
								stop.LogInvalid();
								continue;
							}
							colorStops.push_back(pragma::gui::types::StyledRect::ColorStop {*color, *pos});
						}
						bgStyled->SetGradientStops(colorStops);
					}
				}
			}
		}
	}
	else if(bg)
		bg->SetVisible(false);
}

static void apply_outline(pragma::gui::types::WIBase &el, const pragma::gui::Style &style)
{
	auto *ol = el.GetFirstChildByName("skin_outline");
	if(auto outlineWidth = style.GetPropertyValue<udm::Int32>("outlineWidth"); outlineWidth && *outlineWidth > 0) {
		if(!ol) {
			ol = pragma::gui::WGUI::GetInstance().Create<pragma::gui::types::WIOutlinedRect>(&el);
			ol->SetName("skin_outline");
			ol->SetBackgroundElement(true);
			ol->SetZPos(10);
			ol->SetAlignment(pragma::gui::Alignment::Fill);
		}
		static_cast<pragma::gui::types::WIOutlinedRect *>(ol)->SetOutlineWidth(*outlineWidth);
		if(auto outlineColorProp = style.FindProperty("outlineColor"); outlineColorProp) {
			auto color = outlineColorProp->GetColor();
			if(color)
				pragma::gui::WGUI::GetInstance().GetAnimator().SetStyleValue(el, *ol, pragma::gui::AnimProperty::OutlineColor, color->ToVector4());
		}
		ol->SetVisible(true);
	}
	else if(ol)
		ol->SetVisible(false);
}

void pragma::gui::ConfigSkin::ResolveConstant(std::string &value)
{
	if(value.empty() || value.front() != '$')
		return;
	auto &constants = m_baseJsonSkin->GetConstants();
	auto it = constants.find(value.substr(1));
	if(it != constants.end())
		value = it->second.get<std::string>();
}

static std::optional<pragma::math::EaseType> to_easing(std::string_view s)
{
	using namespace pragma::string::string_switch;
	switch(hash(s)) {
	case "back"_:
		return pragma::math::EaseType::Back;
	case "bounce"_:
		return pragma::math::EaseType::Bounce;
	case "circular"_:
		return pragma::math::EaseType::Circular;
	case "cubic"_:
		return pragma::math::EaseType::Cubic;
	case "elastic"_:
		return pragma::math::EaseType::Elastic;
	case "exponential"_:
		return pragma::math::EaseType::Exponential;
	case "linear"_:
		return pragma::math::EaseType::Linear;
	case "quadratic"_:
		return pragma::math::EaseType::Quadratic;
	case "quartic"_:
		return pragma::math::EaseType::Quartic;
	case "quintic"_:
		return pragma::math::EaseType::Quintic;
	case "sine"_:
		return pragma::math::EaseType::Sine;
	}
	static_assert(pragma::math::to_integral(pragma::math::EaseType::Count) == 11, "Update the list above when new easing types are added!");
	return {};
}

static std::optional<pragma::math::EaseMode> to_easing_mode(std::string_view s)
{
	using namespace pragma::string::string_switch;
	switch(hash(s)) {
	case "in"_:
		return pragma::math::EaseMode::In;
	case "out"_:
		return pragma::math::EaseMode::Out;
	case "inOut"_:
		return pragma::math::EaseMode::InOut;
	}
	return {};
}

static pragma::gui::TransitionSet parse_transitions(const pragma::gui::StyleProperty &prop)
{
	pragma::gui::TransitionSet set {};
	if(prop.GetValue<udm::String>() == std::optional<std::string> {"none"}) // transition: "none" to clear
		return set;
	auto easing = pragma::math::EaseType::Cubic;
	if(auto str = prop.GetValue<udm::String>("easing"); str) {
		if(auto e = to_easing(*str); e)
			easing = *e;
		else
			prop.LogInvalid();
	}
	auto easingMode = pragma::math::EaseMode::Out;
	if(auto str = prop.GetValue<udm::String>("easingMode"); str) {
		if(auto e = to_easing_mode(*str); e)
			easingMode = *e;
		else
			prop.LogInvalid();
	}
	auto delay = prop.GetValue<udm::Float>("delay").value_or(0.f) / 1000.f;
	auto assign = [&](pragma::gui::AnimProperty p, float ms) { set[static_cast<size_t>(p)] = pragma::gui::Transition {ms / 1000.f, delay, easingMode, easing}; };

	static constexpr std::array<std::pair<std::string_view, pragma::gui::AnimProperty>, 8> keys {{{"color", pragma::gui::AnimProperty::Color}, {"alpha", pragma::gui::AnimProperty::Alpha}, {"backgroundColor", pragma::gui::AnimProperty::BackgroundColor},
	  {"borderColor", pragma::gui::AnimProperty::BorderColor}, {"cornerRadii", pragma::gui::AnimProperty::CornerRadii}, {"outlineColor", pragma::gui::AnimProperty::OutlineColor}, {"position", pragma::gui::AnimProperty::Position}, {"translate", pragma::gui::AnimProperty::Translate}}};
	if(auto all = prop.GetValue<udm::Float>("all"); all) // all visual properties (except position)
		for(auto &[name, p] : keys)
			if(p != pragma::gui::AnimProperty::Position)
				assign(p, *all);
	for(auto &[name, p] : keys)
		if(auto ms = prop.GetValue<udm::Float>(name); ms)
			assign(p, *ms);
	return set;
}

void pragma::gui::ConfigSkin::ApplyStyle(types::WIBase &el, Style &style) const
{
	auto &anim = WGUI::GetInstance().GetAnimator();
	if(auto tr = style.FindProperty("transition"); tr)
		anim.SetTransitions(el, parse_transitions(*tr));

	if(auto styleProp = style.FindProperty("style"); styleProp) {
		if(auto styleStr = styleProp->GetValue<udm::String>(); styleStr) {
			auto it = style.propertyMap->properties.find("color");
			if(it == style.propertyMap->properties.end())
				style.propertyMap->properties["color"] = *styleStr;
		}
		else {
			auto &j = *static_cast<const glz::generic_u64 *>(styleProp->property);
			if(j.is_object()) {
				for(auto &[key, child] : j.get_object()) {
					auto it = style.propertyMap->properties.find(key);
					if(it != style.propertyMap->properties.end())
						continue;
					style.propertyMap->properties[key] = child;
				}
			}
		}
	}

	if(auto colorProp = style.FindProperty("color"); colorProp) {
		auto color = colorProp->GetColor();
		if(color)
			WGUI::GetInstance().GetAnimator().SetStyleValue(el, el, AnimProperty::Color, color->ToVector3());
	}

	if(auto alphaProp = style.FindProperty("alpha"); alphaProp) {
		auto alpha = alphaProp->GetValue<udm::UInt8>();
		if(alpha)
			WGUI::GetInstance().GetAnimator().SetStyleValue(el, el, AnimProperty::Alpha, *alpha / static_cast<float>(std::numeric_limits<uint8_t>::max()));
	}

	if(auto visible = style.GetPropertyValue<udm::Boolean>("visible"); visible)
		el.SetVisible(*visible);
	if(auto zIndex = style.GetPropertyValue<udm::Int32>("zIndex"); zIndex)
		el.SetZPos(*zIndex);
	if(auto cursor = style.GetPropertyValue<udm::String>("cursor"); cursor) {
		if(auto cursorEnum = to_cursor_enum(*cursor); cursorEnum)
			el.SetCursor(*cursorEnum);
		else
			style.LogInvalidProperty("cursor");
	}

	el.ApplyStyle(style);

	if(auto minWidth = style.GetPropertyValue<udm::Int32>("minWidth"); minWidth)
		el.SetMinWidth(*minWidth);
	if(auto maxWidth = style.GetPropertyValue<udm::Int32>("maxWidth"); maxWidth)
		el.SetMaxWidth(*maxWidth);
	if(auto minHeight = style.GetPropertyValue<udm::Int32>("minHeight"); minHeight)
		el.SetMinHeight(*minHeight);
	if(auto maxHeight = style.GetPropertyValue<udm::Int32>("maxHeight"); maxHeight)
		el.SetMaxHeight(*maxHeight);

	apply_dimensions(el, style);

	auto marginHandled = false;
	if(auto *parent = dynamic_cast<types::FlexBox *>(el.GetParent()); parent) {
		auto marginProp = style.FindProperty("margin");
		auto marginLeft = style.GetPropertyValue<udm::Int32>("marginLeft");
		auto marginRight = style.GetPropertyValue<udm::Int32>("marginRight");
		auto marginTop = style.GetPropertyValue<udm::Int32>("marginTop");
		auto marginBottom = style.GetPropertyValue<udm::Int32>("marginBottom");
		if(marginProp || marginLeft || marginRight || marginTop || marginBottom) {
			std::array<int32_t, 4> margin {0, 0, 0, 0};
			if(marginProp)
				margin = marginProp->UnpackSpacing();
			if(marginLeft)
				margin[0] = *marginLeft;
			if(marginRight)
				margin[1] = *marginRight;
			if(marginTop)
				margin[2] = *marginTop;
			if(marginBottom)
				margin[3] = *marginBottom;
			parent->SetChildMargin(el, margin[0], margin[1], margin[2], margin[3]);
		}
		marginHandled = true;
	}

	if(auto align = style.GetPropertyValue<udm::String>("align"); align) {
		if(auto it = style.propertyMap->properties.find("alignX"); it == style.propertyMap->properties.end())
			style.propertyMap->properties["alignX"] = *align;
		if(auto it = style.propertyMap->properties.find("alignY"); it == style.propertyMap->properties.end())
			style.propertyMap->properties["alignY"] = *align;
	}

	auto alignX = style.GetPropertyValue<udm::String>("alignX");
	auto alignY = style.GetPropertyValue<udm::String>("alignY");
	if(alignX || alignY) {
		el.ClearAnchor();

		if(alignX) {
			constexpr AlignInfo alignInfoX {{"left", "marginLeft", Anchor::Edge::Left}, {"right", "marginRight", Anchor::Edge::Right}, "offsetX", true};
			apply_anchor_align(el, style, alignInfoX, *alignX, marginHandled);
		}

		if(alignY) {
			constexpr AlignInfo alignInfoY {{"top", "marginTop", Anchor::Edge::Top}, {"bottom", "marginBottom", Anchor::Edge::Bottom}, "offsetY", false};
			apply_anchor_align(el, style, alignInfoY, *alignY, marginHandled);
		}

		el.UpdateAnchorTransform();
	}

	if(auto flex = style.GetPropertyValue<udm::Float>("flex"); flex) {
		auto *parent = dynamic_cast<types::FlexBox *>(el.GetParent());
		if(parent) {
			parent->SetChildFlex(el, *flex);
			if(parent->IsHorizontalBox())
				parent->SetFixedWidth(true);
			if(parent->IsVerticalBox())
				parent->SetFixedHeight(true);
		}
	}

	apply_background(el, style);
	apply_outline(el, style);

	for(auto &[selector, childStyle] : style.descendants) {
		auto matchingDescendants = find_matching_descendants(el, selector);
		for(auto &child : matchingDescendants) {
			// TODO: Do we need this here?
			/*if childStyle.margin then
				local immediateParent = child:GetParent()
				if immediateParent and immediateParent.SetChildMargin then
					local l, t, r, b = unpack_spacing(childStyle.margin)
					immediateParent:SetChildMargin(child, l, t, r, b)
				end
			end*/
			ApplyStyle(*child, childStyle);
		}
	}

	for(auto &[decName, decStyle] : style.decorators) {
		std::string internalName = "skin_dec_" + decName;
		auto *decEl = el.GetFirstChildByName(internalName);
		if(!decEl) {
			auto type = decStyle.GetPropertyValue<udm::String>("type");
			if(type) {
				decEl = WGUI::GetInstance().Create(*type, &el);
				if(decEl) {
					decEl->SetName(internalName);
					decEl->SetBackgroundElement(true, false);
					decEl->SetZPos(-80);
				}
				else
					WGUI::GetInstance().Log(std::format("Failed to create decorator of type '{}'.", *type), util::LogSeverity::Warning);
			}
			else
				WGUI::GetInstance().Log(std::format("Failed to create decorator: No decorator type specified!"), util::LogSeverity::Warning);
		}

		if(decEl) {
			decEl->SetVisible(true);
			ApplyStyle(*decEl, decStyle);
		}
	}
}

void pragma::gui::JsonSkinBase::ClearCache(types::WIBase &el)
{
	auto it = m_cacheData.find(&el);
	if(it == m_cacheData.end())
		return;
	m_cacheData.erase(it);
}
