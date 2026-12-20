// SPDX-FileCopyrightText: (c) 2026 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

export module pragma.gui:config_skin;

export import :skin;
export import pragma.udm;
export import pragma.util;

#ifdef WINDOWS_CLANG_COMPILER_FIX
// Normally defined in pragma.util:global_string_table
// but we have to define it here for now due to a linker bug on Windows
export {
	template<>
	struct std::hash<pragma::util::GString> {
		std::size_t operator()(const pragma::util::GString &k) const { return std::hash<std::string>()(k.c_str()); }
	};
}
#endif

export namespace pragma::gui {
	using JsonData = const void *;

	template<typename T>
	concept is_json_type = std::is_same_v<T, udm::Boolean> || std::is_same_v<T, udm::Double> || std::is_same_v<T, udm::Int64> || std::is_same_v<T, udm::Nil> || std::is_same_v<T, udm::String> || std::is_same_v<T, udm::UInt64>;
	template<typename T>
	concept is_valid_style_property_type = udm::is_ng_type(udm::type_to_enum<T>()) || std::is_same_v<T, udm::String>;

	// Note: These should not need to be exported, but due to a MSVC compiler bug, we have to export them as well
	DLLWGUI udm::Type get_json_udm_type(JsonData j);
	bool is_json_array(JsonData j);
	size_t get_json_array_size(JsonData j);
	JsonData get_json_array_value(JsonData j, size_t index);
	template<typename T>
	    requires(is_json_type<T>)
	T get_json_value(JsonData j);
	//

	template<typename T>
	    requires(gui::is_valid_style_property_type<T>)
	std::optional<T> get_property_value(JsonData j)
	{
		auto jtype = get_json_udm_type(j);
		if(jtype == udm::Type::Invalid)
			return {};
		return udm::visit(jtype, [&j](auto tag) -> std::optional<T> {
			using TJson = typename decltype(tag)::type;
			if constexpr(pragma::gui::is_json_type<TJson> && pragma::gui::is_valid_style_property_type<T> && !std::is_same_v<T, udm::Nil> && !std::is_same_v<TJson, udm::Nil> && udm::is_convertible<TJson, T>()) {
				auto val = get_json_value<TJson>(j);
				return udm::convert<TJson, T>(val);
			}
			else
				return {};
		});
	}

	template<typename T>
	    requires(pragma::gui::is_valid_style_property_type<T>)
	std::optional<std::vector<T>> get_array_values(JsonData j)
	{
		if(!is_json_array(j))
			return {};
		auto size = get_json_array_size(j);
		std::vector<T> values;
		values.reserve(size);
		for(size_t i = 0; i < size; ++i) {
			auto jval = get_json_array_value(j, i);
			auto val = get_property_value<T>(jval);
			if(!val)
				continue;
			values.push_back(*val);
		}
		return values;
	}

	struct DLLWGUI StyleProperty {
		std::string_view name;
		JsonData property = nullptr;
		void LogInvalid() const;
		std::optional<StyleProperty> FindProperty(std::string_view name) const;
		void ToUdmData(const udm::PropertyWrapper &udmData) const;
		std::string DumpToString() const;

		template<typename T>
		    requires(is_valid_style_property_type<T>)
		std::optional<T> GetValue() const
		{
			return get_property_value<T>(property);
		}
		template<typename T>
		    requires(is_valid_style_property_type<T>)
		std::optional<T> GetValue(std::string_view name) const
		{
			auto childProp = FindProperty(name);
			if(!childProp)
				return {};
			return childProp->GetValue<T>();
		}

		template<typename T>
		    requires(pragma::gui::is_valid_style_property_type<T>)
		std::optional<std::vector<T>> GetArrayValues() const
		{
			return get_array_values<T>(property);
		}
		template<typename T>
		    requires(pragma::gui::is_valid_style_property_type<T>)
		std::optional<std::vector<T>> GetArrayValues(std::string_view name) const
		{
			auto childProp = FindProperty(name);
			if(!childProp)
				return {};
			return childProp->GetArrayValues<T>();
		}
		std::optional<std::vector<StyleProperty>> GetArrayProperties() const;
		std::optional<std::vector<StyleProperty>> GetArrayProperties(std::string_view name) const;
		std::array<int32_t, 4> UnpackSpacing() const;
		std::optional<Color> GetColor() const;
	};

	struct DLLWGUI Style {
		struct PropertyMap;
		Style();
		Style(Style &&other);
		Style(const Style &other);
		~Style();
		std::unique_ptr<PropertyMap> propertyMap;
		string::OrderedStringMap<Style> descendants;
		string::OrderedStringMap<Style> decorators;

		Style &operator=(const Style &other);
		Style &operator=(Style &&other);

		void ToUdmData(udm::PropertyWrapper &udmData) const;
		std::optional<StyleProperty> FindProperty(std::string_view name) const;
		string::OrderedStringMap<StyleProperty> GetProperties() const;
		template<typename T>
		    requires(is_valid_style_property_type<T>)
		std::optional<T> GetPropertyValue(std::string_view name, bool logInvalid = true) const
		{
			auto prop = FindProperty(name);
			if(!prop)
				return {};
			auto val = prop->GetValue<T>();
			if(!val) {
				if(logInvalid)
					prop->LogInvalid();
				return {};
			}
			return val;
		}
		template<typename T>
		    requires(is_valid_style_property_type<T>)
		std::optional<std::vector<T>> GetArrayPropertyValues(std::string_view name, bool logInvalid = true) const
		{
			auto prop = FindProperty(name);
			if(!prop)
				return {};
			auto values = prop->GetArrayValues<T>();
			if(!values) {
				if(logInvalid)
					prop->LogInvalid();
				return {};
			}
			return values;
		}
		void LogInvalidProperty(std::string_view name) const
		{
			auto prop = FindProperty(name);
			if(!prop)
				return;
			prop->LogInvalid();
		}
	};

	class JsonSkinBase;
	class DLLWGUI ConfigSkin : public WISkin {
	  public:
		ConfigSkin();
		void Initialize(types::WIBase &el) final;
		void Release(types::WIBase &el) override;
		std::optional<Style> ComputeStyle(types::WIBase &el) const;
		udm::Element *GetCacheData(types::WIBase &el, bool init = true) const;
		std::expected<void, std::string> LoadJson(ufile::IFile &f);
		std::expected<void, std::string> LoadUdm(std::unique_ptr<ufile::IFile> &&f);

		const udm::Property *GetUdmData() const { return m_udmData.get(); }
		std::shared_ptr<udm::Property> ClaimUdmData() const { return m_udmData; }
		JsonSkinBase *GetBaseJsonSkin() { return m_baseJsonSkin.get(); }

		enum class StyleClassState : uint8_t {
			Found = 0,
			NotFound,
		};
		const std::unordered_map<util::GString, StyleClassState> &GetStyleClassStates() const;
	  protected:
		void ResolveConstant(std::string &value);
		virtual void ApplyStyle(types::WIBase &el, Style &style, bool partial = false) const;
		void Load(StyleProperty &styleProp);
		virtual void Initialize(StyleProperty &rootStyle, const udm::PropertyWrapper &data);
		virtual void Initialize(types::WIBase &el, Style &style);
	  private:
		std::shared_ptr<JsonSkinBase> m_baseJsonSkin;
		udm::PProperty m_udmData;
	};
}
