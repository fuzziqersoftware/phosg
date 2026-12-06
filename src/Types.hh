#pragma once

#include <compare>
#include <memory>
#include <stdexcept>
#include <string>

namespace phosg {

template <typename T>
inline constexpr bool is_pair_v = false;

template <typename A, typename B>
inline constexpr bool is_pair_v<std::pair<A, B>> = true;

template <typename T>
inline constexpr bool is_tuple_v = false;

template <typename... Ts>
inline constexpr bool is_tuple_v<std::tuple<Ts...>> = true;

template <typename T>
concept Pair = is_pair_v<std::remove_cvref_t<T>>;

template <typename T>
concept Tuple = is_tuple_v<std::remove_cvref_t<T>>;

template <typename T>
concept PairOrTuple = Pair<T> || Tuple<T>;

template <typename T>
inline constexpr bool is_unique_ptr_v = false;

template <typename T, typename D>
inline constexpr bool is_unique_ptr_v<std::unique_ptr<T, D>> = true;

template <typename T>
inline constexpr bool is_shared_ptr_v = false;

template <typename T>
inline constexpr bool is_shared_ptr_v<std::shared_ptr<T>> = true;

template <typename T>
concept WritableVectorLike = requires(T& obj, T::value_type&& v) {
  typename T::value_type;
  { obj.emplace_back(v) };
};

template <typename T>
concept MapLike = requires {
  typename T::key_type;
  typename T::mapped_type;
};

template <typename T>
concept WritableSetLike = requires(T& obj, T::value_type&& v) {
  typename T::value_type;
  { obj.emplace(v) };
};
template <typename T>
concept WritableMapLike = requires(T& obj, T::key_type&& k, T::mapped_type&& v) {
  typename T::key_type;
  typename T::mapped_type;
  { obj.emplace(k, v) };
};

template <typename T>
concept ArrayLike = requires(const T& obj, size_t index) {
  typename T::value_type;
  obj[index];
  { obj.size() } -> std::convertible_to<size_t>;
};

inline std::partial_ordering partial_order_for_strong_order(std::strong_ordering st_order) {
  if (st_order < 0) {
    return std::partial_ordering::less;
  } else if (st_order > 0) {
    return std::partial_ordering::greater;
  } else {
    return std::partial_ordering::equivalent;
  }
}

template <typename...>
struct always_false {
  static constexpr bool v = false;
};

template <typename T>
T enum_for_name(const char*) {
  static_assert(always_false<T>::v, "unspecialized enum_for_name should never be called");
  throw std::logic_error("unspecialized enum_for_name should never be called");
}

template <typename T>
T enum_for_name(const std::string& s) {
  return enum_for_name<T>(s.c_str());
}

template <typename T>
const char* name_for_enum(T) {
  static_assert(always_false<T>::v, "unspecialized name_for_enum should never be called");
  throw std::logic_error("unspecialized name_for_enum should never be called");
}

} // namespace phosg
