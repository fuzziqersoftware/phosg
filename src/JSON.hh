#pragma once

#include <stddef.h>

#include <compare>
#include <exception>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

#include "Strings.hh"
#include "Types.hh"

namespace phosg {

class JSON {
public:
  enum class StringEscapeMode {
    STANDARD = 0,
    HEX,
    CONTROL_ONLY,
  };
  static std::string escape_string(const std::string& s, StringEscapeMode mode = StringEscapeMode::STANDARD);

  using list_type = std::vector<std::unique_ptr<JSON>>;
  using dict_type = std::unordered_map<std::string, std::unique_ptr<JSON>>;

private:
  template <typename T>
  static constexpr bool is_non_null_trivial_primitive_v =
      std::is_enum_v<T> ||
      std::is_integral_v<T> ||
      std::is_floating_point_v<T> ||
      std::is_same_v<T, bool> ||
      std::is_same_v<T, std::vector<bool>::reference> ||
      std::is_same_v<T, std::vector<bool>::const_reference>;
  template <typename T>
  static constexpr bool is_non_null_primitive_v =
      is_non_null_trivial_primitive_v<T> || std::is_same_v<T, std::string>;
  template <typename T>
  static constexpr bool is_primitive_v = std::is_same_v<T, std::nullptr_t> || is_non_null_primitive_v<T>;

public:
  // Thrown when JSON can't be parsed (note that std::out_of_range may also be thrown if the JSON contains an
  // unterminated string, list, or dict)
  class parse_error : public std::runtime_error {
  public:
    inline explicit parse_error(const std::string& what, size_t pos)
        : runtime_error(std::format("(position {}) {}", pos, what)), pos(pos) {}
    size_t pos;
  };
  // Thrown when a JSON is accessed as the wrong type
  class type_error : public std::runtime_error {
  public:
    using runtime_error::runtime_error;
  };

  // JSON text parsers. If disable_extensions is true, the following nonstandard extensions are not allowed:
  // - Trailing commas in lists and dictionaries
  // - Hexadecimal integers
  // - Single-character trivial constants (n/t/f for null/true/false)
  // - Comments
  // These extensions do not make any standard-compliant JSON unparseable, so they are enabled by default. The inverse
  // function, serialize, has the opposite behavior - it always generates standard-compilant JSON unless extensions are
  // specifically requested. The StringReader variant of this function does not throw if there's extra data after a
  // valid JSON object; the other variants do (unless it's only whitespace).
  static JSON parse(StringReader& r, bool disable_extensions = false, ssize_t max_depth = -1);
  static JSON parse(const char* s, size_t size, bool disable_extensions = false, ssize_t max_depth = -1);
  static JSON parse(const std::string& s, bool disable_extensions = false, ssize_t max_depth = -1);

  // Constructors

  JSON() : value(nullptr) {}
  JSON(std::nullptr_t) : value(nullptr) {}

  JSON(bool v) : value(v) {}

  template <typename T> requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
  JSON(T x) : value(static_cast<int64_t>(x)) {}
  template <typename T> requires(std::is_enum_v<T>)
  JSON(T x) : JSON(name_for_enum<T>(x)) {}

  JSON(double v) : value(v) {}

  JSON(const char* v) : value(std::string{v}) {}
  JSON(const char* v, size_t size) : value(std::string{v, size}) {}
  JSON(const std::string& v) : value(v) {}
  JSON(std::string&& v) : value(std::move(v)) {}

  JSON(list_type&& x) : value(std::move(x)) {}
  template <std::ranges::input_range R, typename... ArgTs>
  requires(!MapLike<R> &&
      !requires(const R& obj, ArgTs&&... args) {{ obj.json(std::forward<ArgTs>(args)...) } -> std::convertible_to<phosg::JSON>; })
  JSON(const R& values, const ArgTs&... args) {
    auto& ret = this->value.emplace<list_type>();
    if constexpr (requires { values.size(); }) {
      ret.reserve(values.size());
    }
    for (const auto& item : values) {
      if constexpr (is_unique_ptr_v<std::ranges::range_value_t<R>> || is_shared_ptr_v<std::ranges::range_value_t<R>>) {
        ret.emplace_back(item ? std::make_unique<JSON>(*item, args...) : nullptr);
      } else {
        ret.emplace_back(std::make_unique<JSON>(item, args...));
      }
    }
  }
  template <typename R, typename... ArgTs>
  requires(!std::ranges::range<R> &&
      ArrayLike<R> &&
      !requires(const R& obj, ArgTs&&... args) {{ obj.json(std::forward<ArgTs>(args)...) } -> std::convertible_to<phosg::JSON>; })
  JSON(const R& values, const ArgTs&... args) {
    auto& ret = this->value.emplace<list_type>();
    ret.reserve(values.size());
    for (size_t z = 0; z < values.size(); z++) {
      if constexpr (is_unique_ptr_v<typename R::value_type> || is_shared_ptr_v<typename R::value_type>) {
        ret.emplace_back(values[z] ? std::make_unique<JSON>(*values[z], args...) : nullptr);
      } else {
        ret.emplace_back(std::make_unique<JSON>(values[z], args...));
      }
    }
  }

  JSON(dict_type&& x) : value(std::move(x)) {}
  template <MapLike M, typename... ArgTs>
  requires(!requires(const M& obj, ArgTs&&... args) {{ obj.json(std::forward<ArgTs>(args)...) } -> std::convertible_to<phosg::JSON>; })
  JSON(const M& values, const ArgTs&... args) {
    auto& ret = this->value.emplace<dict_type>();
    for (const auto& [k, v] : values) {
      if constexpr (is_unique_ptr_v<typename M::mapped_type> || is_shared_ptr_v<typename M::mapped_type>) {
        ret.emplace(JSON::implicit_key_to_json(k), std::make_unique<JSON>(*v, args...));
      } else {
        ret.emplace(JSON::implicit_key_to_json(k), std::make_unique<JSON>(v, args...));
      }
    }
  }

  template <PairOrTuple T>
  JSON(const T& v) {
    auto& ret = this->value.emplace<list_type>();
    ret.reserve(std::tuple_size_v<T>);
    [&]<size_t... I>(std::index_sequence<I...>) {
      ((ret.emplace_back(std::make_unique<phosg::JSON>(std::get<I>(v)))), ...);
    }(std::make_index_sequence<std::tuple_size_v<T>>{});
  }

  template <typename T, typename... ArgTs>
  requires(requires(const T& obj, ArgTs&&... args) {{ obj.json(std::forward<ArgTs>(args)...) } -> std::convertible_to<phosg::JSON>; })
  JSON(const T& obj, ArgTs&&... args) {
    *this = obj.json(std::forward<ArgTs>(args)...);
  }

  static inline JSON list() {
    return JSON(list_type{});
  }
  static JSON list(std::initializer_list<JSON> values) {
    list_type ret;
    for (const auto& v : values) {
      ret.emplace_back(std::make_unique<JSON>(v));
    }
    return JSON(std::move(ret));
  }
  static inline JSON dict() {
    return JSON(dict_type{});
  }
  static JSON dict(std::initializer_list<std::pair<const char*, JSON>> values) {
    dict_type ret;
    for (const auto& [k, v] : values) {
      ret.emplace(k, std::make_unique<JSON>(v));
    }
    return JSON(std::move(ret));
  }

  // Copy/move constructors
  JSON(const JSON& rhs);
  JSON(JSON&& rhs) = default;
  JSON& operator=(const JSON& rhs);
  JSON& operator=(JSON&& rhs) = default;

  ~JSON() = default;

  enum SerializeOption : uint32_t {
    // These options enable serialization behaviors, some of which don't conform to the JSON standard.

    // This option adds whitespace and line breaks to the output to make it easier for humans to read. The output is
    // still standard-compliant.
    FORMAT = 0x04,
    // This option makes lists and dictionaries that don't contain other lists or dictionaries render on multiple lines
    // instead of a single line. No effect if FORMAT is not enabled.
    EXPAND_LEAF_CONTAINERS = 0x40,
    // If this is enabled, all integers are serialized in hexadecimal. This is not standard-compliant, but JSON::parse
    // can parse output generated with this option if disable_extensions is false (the default).
    HEX_INTEGERS = 0x01,
    // If this is enabled, null, true, and false are serialized as single characters (n, t, and f). This is not
    // standard-compliant, but JSON::parse can parse output generated with this option if disable_extensions is false
    // (the default).
    ONE_CHARACTER_TRIVIAL_CONSTANTS = 0x02,
    // If this is enabled, keys in dictionaries are sorted. If not enabled, keys are serialized in the order they're
    // stored, which is arbitrary. Sorting takes a bit of extra time and memory, so if the resulting JSON isn't
    // expected to be read by a human, it's often not worth it. When this is enabled, the output is still
    // standard-compliant.
    SORT_DICT_KEYS = 0x08,
    // If this is enabled, non-ASCII bytes in strings are encoded in a shorter form with the \x code rather than the \u
    // code. This is not standard-compliant.
    HEX_ESCAPE_CODES = 0x10,
    // If this is enabled, non-ASCII bytes in strings are not encoded at all; only the double-quote (") character will
    // be escaped. This is not standard-compliant, but makes non-English UTF-8 strings easier to work with manually.
    ESCAPE_CONTROLS_ONLY = 0x20,
    // If this is enabled, serializing infinity and NaN is not allowed (std::runtime_error is thrown); if not enabled,
    // those values serialize as they do in Python (as "Infinity" or "NaN"), which is not standard-compliant.
    // JSON::parse can parse "Infinity" and "NaN" if disable_extensions is false (the default).
    FORBID_INFINITY_NAN = 0x80,
  };
  std::string serialize(uint32_t options = 0, size_t indent_level = 0) const;

  // Comparison operators
  std::partial_ordering operator<=>(const JSON& other) const;
  std::partial_ordering operator<=>(std::nullptr_t) const; // Same as is_null()
  std::partial_ordering operator<=>(bool v) const;
  std::partial_ordering operator<=>(const char* v) const;
  std::partial_ordering operator<=>(const std::string& v) const;
  template <typename T>
  requires(std::is_integral_v<T> || std::is_floating_point_v<T>)
  std::partial_ordering operator<=>(T v) const {
    const int64_t* stored_vi = std::get_if<2>(&this->value);
    if (stored_vi != nullptr) {
      return *stored_vi <=> v;
    }
    const auto* stored_vf = std::get_if<3>(&this->value);
    return (stored_vf == nullptr ? std::partial_ordering::unordered : (*stored_vf <=> v));
  }
  std::partial_ordering operator<=>(const list_type& v) const;
  std::partial_ordering operator<=>(const dict_type& v) const;

  template <typename T>
  bool operator==(T v) const {
    return (this->operator<=>(v) == std::partial_ordering::equivalent);
  }
  template <typename T>
  bool operator!=(T v) const {
    return (this->operator<=>(v) != std::partial_ordering::equivalent);
  }
  template <typename T>
  bool operator<(T v) const {
    return (this->operator<=>(v) == std::partial_ordering::less);
  }
  template <typename T>
  bool operator<=(T v) const {
    auto r = this->operator<=>(v);
    return (r == std::partial_ordering::equivalent) || (r == std::partial_ordering::less);
  }
  template <typename T>
  bool operator>(T v) const {
    return (this->operator<=>(v) == std::partial_ordering::greater);
  }
  template <typename T>
  bool operator>=(T v) const {
    auto r = this->operator<=>(v);
    return (r == std::partial_ordering::equivalent) || (r == std::partial_ordering::greater);
  }

  // Dict and list element accessors. These are just shorthand for e.g. obj.as_list().at() / obj.as_dict.at()
  JSON& at(const std::string& key);
  const JSON& at(const std::string& key) const;
  JSON& at(size_t index);
  const JSON& at(size_t index) const;

  inline bool get_bool(const std::string& key) const {
    return this->at(key).as_bool();
  }
  inline bool get_bool(size_t index) const {
    return this->at(index).as_bool();
  }
  inline bool get_bool(const std::string& key, bool default_value) const {
    try {
      return this->at(key).as_bool();
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }
  inline bool get_bool(size_t index, bool default_value) const {
    try {
      return this->at(index).as_bool();
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }

  int64_t get_int(const std::string& key) const {
    return this->at(key).as_int();
  }
  int64_t get_int(size_t index) const {
    return this->at(index).as_int();
  }
  int64_t get_int(const std::string& key, int64_t default_value) const {
    try {
      return this->at(key).as_int();
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }
  int64_t get_int(size_t index, int64_t default_value) const {
    try {
      return this->at(index).as_int();
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }

  double get_float(const std::string& key) const {
    return this->at(key).as_float();
  }
  double get_float(size_t index) const {
    return this->at(index).as_float();
  }
  double get_float(const std::string& key, double default_value) const {
    try {
      return this->at(key).as_float();
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }
  double get_float(size_t index, double default_value) const {
    try {
      return this->at(index).as_float();
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }

  template <typename T>
  requires(std::is_enum_v<T>)
  T get_enum(const std::string& key) const {
    return enum_for_name<T>(this->at(key).as_string().c_str());
  }
  template <typename T>
  requires(std::is_enum_v<T>)
  T get_enum(size_t index) const {
    return enum_for_name<T>(this->at(index).as_string().c_str());
  }
  template <typename T>
  requires(std::is_enum_v<T>)
  T get_enum(const std::string& key, T default_value) const {
    try {
      return enum_for_name<T>(this->at(key).as_string().c_str());
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }
  template <typename T>
  requires(std::is_enum_v<T>)
  T get_enum(size_t index, T default_value) const {
    try {
      return enum_for_name<T>(this->at(index).as_string().c_str());
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }

  inline const std::string& get_string(const std::string& key) const {
    return this->at(key).as_string();
  }
  inline const std::string& get_string(size_t index) const {
    return this->at(index).as_string();
  }
  inline const std::string& get_string(const std::string& key, const std::string& default_value) const {
    try {
      return this->at(key).as_string();
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }
  inline const std::string& get_string(size_t index, const std::string& default_value) const {
    try {
      return this->at(index).as_string();
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }
  inline const list_type& get_list(const std::string& key) const {
    return this->at(key).as_list();
  }
  inline const list_type& get_list(size_t index) const {
    return this->at(index).as_list();
  }
  inline const dict_type& get_dict(const std::string& key) const {
    return this->at(key).as_dict();
  }
  inline const dict_type& get_dict(size_t index) const {
    return this->at(index).as_dict();
  }
  inline const JSON& get(const std::string& key, const JSON& default_value) const {
    try {
      return this->at(key);
    } catch (const std::out_of_range&) {
      return default_value;
    }
  }

  // Type-checking accessors. If the object is the requested type, returns the value; otherwise, throws type_error.
  // The int and float types are "special" in that they are implicitly convertible to each other; for example, calling
  // as_float() on an int object does not throw and instead returns a (possibly less precise) value. To know if an
  // implicit conversion occurred, the caller can use is_int()/is_float(). This is designed this way because JSON does
  // not differentiate between integers and floating-point numbers; the separate types are an extension implemented in
  // this library in order to support precise values for the full range of 64-bit integers.
  bool as_bool() const { return this->as<bool>(); }
  int64_t as_int() const { return this->as<int64_t>(); }
  double as_float() const { return this->as<double>(); }
  std::string& as_string() { return this->as<std::string>(); }
  const std::string& as_string() const { return this->as<std::string>(); }
  list_type& as_list() { return this->as<list_type>(); }
  const list_type& as_list() const { return this->as<list_type>(); }
  dict_type& as_dict() { return this->as<dict_type>(); }
  const dict_type& as_dict() const { return this->as<dict_type>(); }

  // Destructuring templates
  template <typename T> requires(std::is_same_v<T, phosg::JSON>)
  T& as() {
    return *this;
  }
  template <typename T> requires(std::is_same_v<T, phosg::JSON>)
  const T& as() const {
    return *this;
  }
  template <typename T> requires(std::is_same_v<T, bool>)
  T as() const {
    if (!this->is_bool()) {
      throw type_error("JSON value cannot be accessed as a bool");
    }
    return std::get<bool>(this->value);
  }
  template <typename T> requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
  T as() const {
    if (this->is_int()) {
      return std::get<int64_t>(this->value);
    } else if (this->is_float()) {
      return std::get<double>(this->value);
    } else {
      throw type_error("JSON value cannot be accessed as an int");
    }
  }
  template <typename T> requires(std::is_floating_point_v<T>)
  T as() const {
    if (this->is_int()) {
      return std::get<int64_t>(this->value);
    } else if (this->is_float()) {
      return std::get<double>(this->value);
    } else {
      throw type_error("JSON value cannot be accessed as a float");
    }
  }
  template <typename T> requires(std::is_same_v<T, std::string>)
  T& as() {
    if (!this->is_string()) {
      throw type_error("JSON value cannot be accessed as a string");
    }
    return std::get<std::string>(this->value);
  }
  template <typename T> requires(std::is_same_v<T, std::string>)
  const T& as() const {
    if (!this->is_string()) {
      throw type_error("JSON value cannot be accessed as a string");
    }
    return std::get<std::string>(this->value);
  }
  template <typename T> requires(std::is_same_v<T, list_type>)
  T& as() {
    if (!this->is_list()) {
      throw type_error("JSON value cannot be accessed as a list");
    }
    return std::get<list_type>(this->value);
  }
  template <typename T> requires(std::is_same_v<T, list_type>)
  const T& as() const {
    if (!this->is_list()) {
      throw type_error("JSON value cannot be accessed as a list");
    }
    return std::get<list_type>(this->value);
  }
  template <typename T> requires(std::is_same_v<T, dict_type>)
  T& as() {
    if (!this->is_dict()) {
      throw type_error("JSON value cannot be accessed as a dict");
    }
    return std::get<dict_type>(this->value);
  }
  template <typename T> requires(std::is_same_v<T, dict_type>)
  const T& as() const {
    if (!this->is_dict()) {
      throw type_error("JSON value cannot be accessed as a dict");
    }
    return std::get<dict_type>(this->value);
  }

  template <WritableVectorLike VecT, typename... ArgTs> requires(!std::is_same_v<VecT, list_type>)
  VecT as(const ArgTs&... args) const {
    using T = VecT::value_type;
    VecT ret;
    const auto& list = this->as_list();
    if constexpr (requires { ret.reserve(list.size()); }) {
      ret.reserve(list.size());
    }
    for (const auto& item : list) {
      ret.emplace_back(item->as<T, ArgTs...>(args...));
    }
    return ret;
  }
  template <WritableSetLike SetT, typename... ArgTs> requires(!WritableMapLike<SetT>)
  SetT as(const ArgTs&... args) const {
    using T = SetT::value_type;
    SetT ret;
    const auto& list = this->as_list();
    for (const auto& item : list) {
      ret.emplace(item->as<T, ArgTs...>(args...));
    }
    return ret;
  }
  template <ArrayLike ArrT, typename... ArgTs> requires(!WritableVectorLike<ArrT> && !WritableSetLike<ArrT>)
  ArrT as(const ArgTs&... args) const {
    using T = ArrT::value_type;
    ArrT ret;
    const auto& list = this->as_list();
    if (list.size() != ret.size()) {
      throw std::runtime_error(std::format(
          "List length is incorrect (expected {} items, received {} items)", ret.size(), list.size()));
    }
    for (size_t z = 0; z < ret.size(); z++) {
      ret[z] = list[z]->as<T, ArgTs...>(args...);
    }
    return ret;
  }
  template <WritableMapLike MapT, typename... ArgTs> requires(!std::is_same_v<MapT, dict_type>)
  MapT as(const ArgTs&... args) const {
    using K = MapT::key_type;
    using V = MapT::mapped_type;
    MapT ret;
    for (const auto& [k, v] : this->as_dict()) {
      ret.emplace(JSON::implicit_json_to_key<K>(k), v->as<V, ArgTs...>(args...));
    }
    return ret;
  }
  template <PairOrTuple T>
  T as() const {
    const auto& list = this->as_list();
    if (list.size() != std::tuple_size_v<T>) {
      throw std::runtime_error(std::format(
          "List length is incorrect (expected {} items, received {} items)", std::tuple_size_v<T>, list.size()));
    }
    return [&]<size_t... I>(std::index_sequence<I...>) {
      return T{this->as_list()[I]->template as<std::tuple_element_t<I, T>>()...};
    }(std::make_index_sequence<std::tuple_size_v<T>>{});
  }
  template <typename T, typename... ArgTs> requires(is_unique_ptr_v<T>)
  T as(const ArgTs&... args) const {
    return std::make_unique<typename T::element_type>(this->as<typename T::element_type>(args...));
  }
  template <typename T, typename... ArgTs> requires(is_shared_ptr_v<T>)
  T as(const ArgTs&... args) const {
    return std::make_shared<typename T::element_type>(this->as<typename T::element_type>(args...));
  }
  template <typename T, typename... ArgTs> requires(std::constructible_from<T, const phosg::JSON&, const ArgTs&...>)
  T as(const ArgTs&... args) const {
    return T(*this, args...);
  }
  template <typename T, typename... ArgTs> requires(requires(const JSON& v, const ArgTs&... args) { T::from_json(v, args...); })
  T as(const ArgTs&... args) const {
    return T::from_json(*this, args...);
  }
  template <typename T> requires(std::is_enum_v<T>)
  T as() const {
    return phosg::enum_for_name<T>(this->as<std::string>());
  }

  // Type inspectors
  inline bool is_null() const {
    return holds_alternative<std::nullptr_t>(this->value);
  }
  inline bool is_bool() const {
    return holds_alternative<bool>(this->value);
  }
  inline bool is_int() const {
    return holds_alternative<int64_t>(this->value);
  }
  inline bool is_float() const {
    return holds_alternative<double>(this->value);
  }
  inline bool is_string() const {
    return holds_alternative<std::string>(this->value);
  }
  inline bool is_list() const {
    return holds_alternative<list_type>(this->value);
  }
  inline bool is_dict() const {
    return holds_alternative<dict_type>(this->value);
  }

  // Container-like functions. These throw type_error if the value is not a list or dict; otherwise, they behave like
  // the corresponding functions on std::vector or std::unordered_map.
  size_t size() const;
  bool empty() const;
  void clear();

  inline void swap(JSON& other) {
    this->value.swap(other.value);
  }

  // Vector-like functions
  inline JSON& front() {
    return *this->as_list().front();
  }
  inline const JSON& front() const {
    return *this->as_list().front();
  }
  inline JSON& back() {
    return *this->as_list().back();
  }
  inline const JSON& back() const {
    return *this->as_list().back();
  }
  inline JSON& emplace_back(JSON&& item) {
    return *this->as_list().emplace_back(new JSON(std::move(item)));
  }
  inline void resize(size_t new_size, const JSON& new_values = nullptr) {
    auto& l = this->as_list();
    if (l.size() < new_size) {
      l.reserve(new_size);
      while (l.size() < new_size) {
        l.emplace_back(new JSON(new_values));
      }
    } else if (l.size() > new_size) {
      l.resize(new_size);
    }
  }

  // Map-like functions
  inline std::pair<dict_type::iterator, bool> emplace(std::string&& key, JSON&& item) {
    return this->as_dict().emplace(std::move(key), new JSON(std::move(item)));
  }
  inline std::pair<dict_type::iterator, bool> emplace(const std::string& key, JSON&& item) {
    return this->as_dict().emplace(key, new JSON(std::move(item)));
  }
  inline std::pair<dict_type::iterator, bool> insert(const std::string& key, const JSON& item) {
    return this->as_dict().emplace(key, new JSON(item));
  }
  inline size_t erase(const std::string& key) {
    return this->as_dict().erase(key);
  }
  inline size_t count(const std::string& key) const {
    return this->as_dict().count(key);
  }
  inline bool contains(const std::string& key) const {
    return this->as_dict().contains(key);
  }

private:
  template <typename T>
  bool is() const {
    return holds_alternative<T>(this->value);
  }

  template <typename T> requires(requires(const T& k) { k.str(); })
  static std::string implicit_key_to_json(const T& k) {
    return k.str();
  }
  template <typename T> requires(std::is_integral_v<T>)
  static std::string implicit_key_to_json(const T& k) {
    return std::format("{:d}", k);
  }
  template <typename T> requires(std::is_same_v<T, std::string>)
  static std::string implicit_key_to_json(const T& k) {
    return k;
  }
  template <typename T> requires(std::is_enum_v<T>)
  static std::string implicit_key_to_json(const T& k) {
    return name_for_enum<T>(k);
  }

  template <typename T> requires(std::is_integral_v<T>)
  static T implicit_json_to_key(const std::string& k) {
    return std::stoll(k, nullptr, 0);
  }
  template <typename T> requires(std::is_same_v<T, std::string>)
  static T implicit_json_to_key(const std::string& k) {
    return k;
  }
  template <typename T> requires(std::is_enum_v<T>)
  static T implicit_json_to_key(const std::string& k) {
    return enum_for_name<T>(k);
  }

  std::variant<std::nullptr_t, bool, int64_t, double, std::string, list_type, dict_type> value;
};

} // namespace phosg
