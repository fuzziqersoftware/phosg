#pragma once

#include <stdint.h>
#include <string.h>
#include <sys/types.h>

#include <charconv>
#include <cstdarg>
#include <deque>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "Encoding.hh"
#include "Filesystem.hh"
#include "Platform.hh"

#ifdef PHOSG_WINDOWS
// Apparently Windows doesn't have iovec; we define it outside of the phosg namespace so code that uses it won't have
// to special-case Windows or use `using iovec = phosg::iovec`.
struct iovec {
  void* iov_base;
  size_t iov_len;
};
#endif

namespace phosg {

template <typename... ArgTs>
void fwrite_fmt(FILE* f, std::format_string<ArgTs...> fmt, ArgTs&&... args) {
  fwritex(f, std::format(fmt, std::forward<ArgTs>(args)...));
}

std::unique_ptr<void, void (*)(void*)> malloc_unique(size_t size);

std::string toupper(std::string_view s);
std::string tolower(std::string_view s);

std::string str_replace_all(std::string_view s, const char* target, const char* replacement);

template <typename StrT>
void strip_trailing_zeroes(StrT& s) {
  size_t index = s.find_last_not_of('\0');
  if (index != StrT::npos) {
    s.resize(index + 1);
  } else if (!s.empty() && s[0] == '\0') {
    s.resize(0); // String is entirely zeroes
  }
}

template <typename StrT>
void strip_trailing_whitespace(StrT& s) {
  size_t index = s.find_last_not_of(" \t\r\n");
  if (index != StrT::npos) {
    s.resize(index + 1);
  } else if (!s.empty() && ((s[0] == ' ') || (s[0] == '\t') || (s[0] == '\r') || (s[0] == '\n'))) {
    s.resize(0); // String is entirely whitespace
  }
}

template <typename StrT>
StrT strip_trailing_whitespace_view(StrT s) {
  size_t index = s.find_last_not_of(" \t\r\n");
  if (index != StrT::npos) {
    return s.substr(0, index + 1);
  } else if (!s.empty() && ((s[0] == ' ') || (s[0] == '\t') || (s[0] == '\r') || (s[0] == '\n'))) {
    return StrT{}; // String is entirely whitespace
  } else {
    return s;
  }
}

template <typename StrT>
void strip_leading_whitespace(StrT& s) {
  size_t index = s.find_first_not_of(" \t\r\n");
  if (index != StrT::npos) {
    s = s.substr(index);
  } else if (!s.empty() && ((s[0] == ' ') || (s[0] == '\t') || (s[0] == '\r') || (s[0] == '\n'))) {
    s.resize(0); // String is entirely whitespace
  }
}

template <typename StrT>
StrT strip_leading_whitespace_view(StrT s) {
  size_t index = s.find_first_not_of(" \t\r\n");
  if (index != StrT::npos) {
    return s.substr(index);
  } else if (!s.empty() && ((s[0] == ' ') || (s[0] == '\t') || (s[0] == '\r') || (s[0] == '\n'))) {
    return StrT{}; // String is entirely whitespace
  } else {
    return s;
  }
}

template <typename StrT>
void strip_whitespace(StrT& s) {
  size_t start_index = s.find_first_not_of(" \t\r\n");
  size_t end_index = s.find_last_not_of(" \t\r\n");
  if (start_index != StrT::npos && end_index != StrT::npos) {
    if (start_index) {
      s = s.substr(start_index, end_index - start_index + 1);
    } else {
      s.resize(end_index + 1);
    }
  } else if (!s.empty() && ((s[0] == ' ') || (s[0] == '\t') || (s[0] == '\r') || (s[0] == '\n'))) {
    s.resize(0); // String is entirely whitespace
  }
}

template <typename StrT>
StrT strip_whitespace_view(StrT s) {
  size_t start_index = s.find_first_not_of(" \t\r\n");
  size_t end_index = s.find_last_not_of(" \t\r\n");
  if (start_index != StrT::npos && end_index != StrT::npos) {
    if (start_index) {
      return s.substr(start_index, end_index - start_index + 1);
    } else {
      return s.substr(0, end_index + 1);
    }
  } else if (!s.empty() && ((s[0] == ' ') || (s[0] == '\t') || (s[0] == '\r') || (s[0] == '\n'))) {
    return StrT{}; // String is entirely whitespace
  } else {
    return s;
  }
}

template <typename IntT, typename StrT>
IntT int_for_string_view(StrT s) {
  if (s.starts_with("+")) {
    s = s.substr(1);
  }
  int base = 10;
  bool negative = false;
  if (s.starts_with("-0x") || s.starts_with("-0X")) {
    s = s.substr(3);
    base = 16;
    negative = true;
  } else if (s.starts_with("0x") || s.starts_with("0X")) {
    s = s.substr(2);
    base = 16;
  }

  IntT value;
  auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value, base);

  if (ec == std::errc::invalid_argument || ptr != s.data() + s.size()) {
    throw std::invalid_argument("invalid number");
  }
  if (ec == std::errc::result_out_of_range) {
    throw std::out_of_range("number out of range");
  }

  return negative ? (-value) : value;
}

enum StripCommentsFlag : uint8_t {
  TRACK_QUOTES = 0x01, // Comments cannot begin if inside a quoted string
  C_STYLE_MULTILINE = 0x02, // Removes comments like /* this */ (including across multiple lines)
  CC_STYLE_INLINE = 0x04, // Removes comments like // this
  PY_STYLE_INLINE = 0x08, // Removes comments like # this
  ASM_STYLE_INLINE = 0x10, // Removes comments like ; this
  SQL_STYLE_INLINE = 0x20, // Removes comments like -- this
  DEFAULT = 0x0F,
  ALL = 0x3F,
};

template <typename StrT>
void strip_comments_inplace(StrT& s, uint8_t flags = StripCommentsFlag::DEFAULT) {
  using Flag = StripCommentsFlag;
  enum class Phase {
    TEXT = 0,
    C_STYLE_MULTILINE,
    INLINE,
    SINGLE_QUOTE_STRING,
    DOUBLE_QUOTE_STRING,
  };
  Phase phase = Phase::TEXT;

  size_t write_offset = 0;
  for (size_t z = 0; z < s.size();) {
    switch (phase) {
      case Phase::TEXT:
        if ((flags & Flag::C_STYLE_MULTILINE) && (s[z] == '/') && (z + 1 < s.size()) && (s[z + 1] == '*')) {
          phase = Phase::C_STYLE_MULTILINE;
          z += 2;
        } else if (
            ((flags & Flag::CC_STYLE_INLINE) && (s[z] == '/') && (z + 1 < s.size()) && (s[z + 1] == '/')) ||
            ((flags & Flag::SQL_STYLE_INLINE) && (s[z] == '-') && (z + 1 < s.size()) && (s[z + 1] == '-')) ||
            ((flags & Flag::PY_STYLE_INLINE) && (s[z] == '#')) ||
            ((flags & Flag::ASM_STYLE_INLINE) && (s[z] == ';'))) {
          phase = Phase::INLINE;
          z += 2;
        } else if ((flags & Flag::TRACK_QUOTES) && ((s[z] == '\'') || (s[z] == '\"'))) {
          phase = (s[z] == '\'') ? Phase::SINGLE_QUOTE_STRING : Phase::DOUBLE_QUOTE_STRING;
          s[write_offset++] = s[z++];
        } else {
          s[write_offset++] = s[z++];
        }
        break;

      case Phase::C_STYLE_MULTILINE:
        if ((s[z] == '*') && (z + 1 < s.size()) && (s[z + 1] == '/')) {
          phase = Phase::TEXT;
          z += 2;
        } else if (s[z] == '\n') {
          s[write_offset++] = s[z++];
        } else {
          z++;
        }
        break;

      case Phase::INLINE:
        if (s[z++] == '\n') {
          s[write_offset++] = '\n';
          phase = Phase::TEXT;
        }
        break;

      case Phase::SINGLE_QUOTE_STRING:
      case Phase::DOUBLE_QUOTE_STRING:
        char quote_ch = (phase == Phase::SINGLE_QUOTE_STRING) ? '\'' : '\"';
        if (s[z] == '\\') {
          s[write_offset++] = s[z++];
          if (z < s.size()) {
            s[write_offset++] = s[z++];
          }
        } else if (s[z] == quote_ch) {
          s[write_offset++] = s[z++];
          phase = Phase::TEXT;
        } else {
          s[write_offset++] = s[z++];
        }
        break;
    }
  }

  s.resize(write_offset);
}

std::string escape_quotes(std::string_view s);
std::string escape_controls(std::string_view s, bool escape_non_ascii);
std::string escape_url(std::string_view s, bool escape_slash = false);

inline std::string escape_controls_ascii(std::string_view s) {
  return escape_controls(s, true);
}
inline std::string escape_controls_utf8(std::string_view s) {
  return escape_controls(s, false);
}

uint8_t value_for_hex_char(char x);

template <std::integral T>
requires(std::is_unsigned_v<T>)
std::string hex(T value) {
  return std::format("0x{:0{}X}", value, sizeof(T) * 2);
}

template <std::integral T>
requires(std::is_signed_v<T>)
std::string hex(T value) {
  using U = std::make_unsigned_t<T>;
  U value_u = (value < 0) ? (U{} - static_cast<U>(value)) : static_cast<U>(value);
  return std::format("{}0x{:0{}X}", (value < 0) ? "-" : "", value_u, sizeof(T) * 2);
}

template <ConvertedEndian T>
std::string hex(T&& value) {
  return hex<typename T::ExposedType>(value);
}

// windows.h apparently #defines ERROR, hence the prefixes here :|
enum class LogLevel : int {
  L_USE_DEFAULT = -1,
  L_DEBUG = 0,
  L_INFO = 1,
  L_WARNING = 2,
  L_ERROR = 3,
  L_DISABLED = 4,
};

template <>
LogLevel enum_for_name<LogLevel>(const char* name);
template <>
const char* name_for_enum<LogLevel>(LogLevel level);

LogLevel log_level();
void set_log_level(LogLevel new_level);

inline bool should_log(LogLevel incoming_level, LogLevel min_level) {
  return (static_cast<int>(incoming_level) >= static_cast<int>(min_level));
}

inline bool should_log(LogLevel incoming_level) {
  return should_log(incoming_level, log_level());
}

std::string format_log_time_prefix(LogLevel level);

template <LogLevel Level, typename... ArgTs>
bool log_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) {
  if (!should_log(Level, log_level())) {
    return false;
  }
  fwrite_fmt(stderr, "{}{}\n", format_log_time_prefix(Level), std::format(fmt, std::forward<ArgTs>(args)...));
  return true;
}

template <typename... ArgTs>
bool log_debug_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) {
  return log_f<LogLevel::L_DEBUG>(std::forward<std::format_string<ArgTs...>>(fmt), std::forward<ArgTs>(args)...);
}
template <typename... ArgTs>
bool log_info_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) {
  return log_f<LogLevel::L_INFO>(std::forward<std::format_string<ArgTs...>>(fmt), std::forward<ArgTs>(args)...);
}
template <typename... ArgTs>
bool log_warning_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) {
  return log_f<LogLevel::L_WARNING>(std::forward<std::format_string<ArgTs...>>(fmt), std::forward<ArgTs>(args)...);
}
template <typename... ArgTs>
bool log_error_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) {
  return log_f<LogLevel::L_ERROR>(std::forward<std::format_string<ArgTs...>>(fmt), std::forward<ArgTs>(args)...);
}

struct PrefixedLogger {
  std::string prefix;
  LogLevel min_level;

  explicit PrefixedLogger(std::string_view prefix, LogLevel min_level = LogLevel::L_USE_DEFAULT);

  PrefixedLogger sub(std::string_view prefix, LogLevel min_level = LogLevel::L_USE_DEFAULT) const;

  inline LogLevel effective_level() const {
    return this->min_level == LogLevel::L_USE_DEFAULT ? log_level() : this->min_level;
  }

  inline bool should_log(LogLevel incoming_level) const {
    return (static_cast<int>(incoming_level) >= static_cast<int>(this->effective_level()));
  }

  template <LogLevel Level, typename... ArgTs>
  bool log_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) const {
    if (!this->should_log(Level)) {
      return false;
    }
    fwrite_fmt(stderr, "{}{}{}\n",
        format_log_time_prefix(Level), this->prefix, std::format(fmt, std::forward<ArgTs>(args)...));
    return true;
  }

  template <typename... ArgTs>
  bool debug_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) const {
    return this->log_f<LogLevel::L_DEBUG>(std::forward<std::format_string<ArgTs...>>(fmt), std::forward<ArgTs>(args)...);
  }
  template <typename... ArgTs>
  bool info_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) const {
    return this->log_f<LogLevel::L_INFO>(std::forward<std::format_string<ArgTs...>>(fmt), std::forward<ArgTs>(args)...);
  }
  template <typename... ArgTs>
  bool warning_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) const {
    return this->log_f<LogLevel::L_WARNING>(std::forward<std::format_string<ArgTs...>>(fmt), std::forward<ArgTs>(args)...);
  }
  template <typename... ArgTs>
  bool error_f(std::format_string<ArgTs...> fmt, ArgTs&&... args) const {
    return this->log_f<LogLevel::L_ERROR>(std::forward<std::format_string<ArgTs...>>(fmt), std::forward<ArgTs>(args)...);
  }
};

constexpr char DEFAULT_PARENS[] = "()[]{}\'\'\"\"";
constexpr char DEFAULT_PARENS_WITH_ANGLE_BRACKETS[] = "()[]{}<>\'\'\"\"";

std::vector<std::string> split(std::string_view s, char delim, size_t max_splits = 0);
std::vector<std::wstring> split(std::wstring_view s, wchar_t delim, size_t max_splits = 0);
std::vector<std::string_view> split_view(std::string_view s, char delim, size_t max_splits = 0);
std::vector<std::wstring_view> split_view(std::wstring_view s, wchar_t delim, size_t max_splits = 0);
std::vector<std::string> split_context(
    std::string_view s, char delim, size_t max_splits = 0, std::string_view parens = DEFAULT_PARENS);
std::vector<std::string_view> split_context_view(
    std::string_view s, char delim, size_t max_splits = 0, std::string_view parens = DEFAULT_PARENS);

std::vector<std::string> split_args(std::string_view s);

template <typename ItemContainerT, typename DelimiterT>
std::string join(const ItemContainerT& items, DelimiterT& delim) {
  std::string ret;
  bool add_delim = false;
  for (const auto& item : items) {
    if (add_delim) {
      ret += delim;
    } else {
      add_delim = true;
    }
    ret += item;
  }
  return ret;
}

template <typename ItemContainerT>
std::string join(const ItemContainerT& items) {
  std::string ret;
  for (const auto& item : items) {
    ret += item;
  }
  return ret;
}

size_t skip_whitespace(std::string_view s, size_t offset);
size_t skip_whitespace(const char* s, size_t offset);
size_t skip_non_whitespace(std::string_view s, size_t offset);
size_t skip_non_whitespace(const char* s, size_t offset);
size_t skip_word(std::string_view s, size_t offset);
size_t skip_word(const char* s, size_t offset);

std::string string_for_error(int error);

enum class TerminalFormat {
  END = -1,
  NORMAL = 0,
  BOLD = 1,
  UNDERLINE = 4,
  BLINK = 5,
  INVERSE = 7,
  FG_BLACK = 30,
  FG_RED = 31,
  FG_GREEN = 32,
  FG_YELLOW = 33,
  FG_BLUE = 34,
  FG_MAGENTA = 35,
  FG_CYAN = 36,
  FG_GRAY = 37,
  FG_WHITE = 38,
  BG_BLACK = 40,
  BG_RED = 41,
  BG_GREEN = 42,
  BG_YELLOW = 43,
  BG_BLUE = 44,
  BG_MAGENTA = 45,
  BG_CYAN = 46,
  BG_GRAY = 47,
  BG_WHITE = 48,
};

std::string vformat_color_escape(TerminalFormat color, va_list va);
std::string format_color_escape(TerminalFormat color, ...);
void print_color_escape(FILE* stream, TerminalFormat color, ...);

template <typename WriteFnT, TerminalFormat... Formats>
requires std::is_invocable_r_v<void, WriteFnT, const void*, size_t>
class TerminalFormatGuard {
public:
  TerminalFormatGuard(WriteFnT& write_data, bool active = true) : write_data(write_data), active(active) {
    if (this->active) {
      std::string e = format_color_escape(Formats..., TerminalFormat::END);
      this->write_data(e.data(), e.size());
    }
  }
  ~TerminalFormatGuard() {
    if (this->active) {
      std::string e = format_color_escape(TerminalFormat::NORMAL, TerminalFormat::END);
      this->write_data(e.data(), e.size());
    }
  }

private:
  WriteFnT& write_data;
  bool active;
};

void print_indent(FILE* stream, int indent_level);

enum ParseDataFlags {
  ALLOW_FILES = 1,
};

enum FormatDataStringFlags {
  SKIP_STRINGS = 0x0001,
  HEX_ONLY = 0x0001,
};

std::string parse_data_string(std::string_view s, std::string* mask = nullptr, uint64_t flags = 0);
std::string format_data_string(std::string_view data, std::string_view mask, uint64_t flags = 0);
std::string format_data_string(std::string_view data, uint64_t flags = 0);
std::string format_data_string(const void* data, size_t size, const void* mask = nullptr, uint64_t flags = 0);

std::string format_size(size_t size, bool include_bytes = false);
size_t parse_size(const char* str);

class BitReader {
public:
  BitReader();
  explicit BitReader(std::shared_ptr<std::string> data, size_t offset_bits = 0);
  BitReader(std::string_view data, size_t offset = 0);
  BitReader(const void* data, size_t size, size_t offset = 0);
  virtual ~BitReader() = default;

  size_t where() const;
  size_t size() const;
  size_t remaining() const;
  void truncate(size_t new_size);
  void go(size_t offset);
  void skip(size_t bits);
  bool eof() const;

  uint64_t pread(size_t offset, uint8_t size = 1) const;
  uint64_t read(uint8_t size = 1, bool advance = true);

private:
  std::shared_ptr<std::string> owned_data;
  const uint8_t* data;
  size_t length_bits;
  size_t offset_bits;
};

// This class exists because apparently vector<bool> isn't required to store its elements continguously, and in many
// reverse-engineering situations we definitely want the bits to all be contiguous.
class BitWriter {
public:
  BitWriter();
  ~BitWriter() = default;

  size_t size() const;
  void reset();

  void truncate(size_t bits);

  void write(bool v);

  inline std::string& str() {
    return this->data;
  }
  inline std::string_view str() const {
    return this->data;
  }

private:
  std::string data;
  uint8_t last_byte_unset_bits;
};

class StringReader {
public:
  StringReader();
  explicit StringReader(std::shared_ptr<std::string> data, size_t offset = 0);
  StringReader(const void* data, size_t size, size_t offset = 0);
  StringReader(std::string_view data, size_t offset = 0);
  virtual ~StringReader() = default;

  size_t where() const;
  size_t size() const;
  size_t remaining() const;
  void truncate(size_t new_size);
  void go(size_t offset);
  void skip(size_t bytes);
  bool skip_if(const void* data, size_t size);
  bool eof() const;
  std::string_view all() const;

  StringReader sub(size_t offset) const;
  StringReader sub(size_t offset, size_t size) const;
  StringReader subx(size_t offset) const;
  StringReader subx(size_t offset, size_t size) const;
  StringReader extract();
  StringReader extract(size_t size);
  StringReader extractx(size_t size);
  BitReader sub_bits(size_t offset) const;
  BitReader sub_bits(size_t offset, size_t size) const;
  BitReader subx_bits(size_t offset) const;
  BitReader subx_bits(size_t offset, size_t size) const;
  BitReader extract_bits();
  BitReader extract_bits(size_t size);
  BitReader extractx_bits(size_t size);

  const char* peek(size_t size);

  std::string_view read(size_t size, bool advance = true);
  std::string_view readx(size_t size, bool advance = true);
  size_t read(void* data, size_t size, bool advance = true);
  void readx(void* data, size_t size, bool advance = true);
  std::string_view pread(size_t offset, size_t size) const;
  std::string_view preadx(size_t offset, size_t size) const;
  size_t pread(size_t offset, void* data, size_t size) const;
  void preadx(size_t offset, void* data, size_t size) const;

  inline const void* pgetv(size_t offset, size_t size) const {
    if (offset + size > this->length) {
      throw std::out_of_range("end of string");
    }
    return this->data + offset;
  }
  template <typename T>
  const T& pget(size_t offset, size_t size = sizeof(T)) const {
    return *reinterpret_cast<const T*>(this->pgetv(offset, size));
  }

  inline const void* getv(size_t size, bool advance = true) {
    const void* ret = this->pgetv(this->offset, size);
    if (advance) {
      this->offset += size;
    }
    return ret;
  }
  template <typename T>
  const T& get(bool advance = true, size_t size = sizeof(T)) {
    const T& ret = this->pget<T>(this->offset, size);
    if (advance) {
      this->offset += size;
    }
    return ret;
  }

  template <typename T>
  const T* pget_array(size_t offset, size_t count) const {
    return reinterpret_cast<const T*>(this->pgetv(offset, count * sizeof(T)));
  }
  template <typename T>
  const T* get_array(size_t count, bool advance = true) {
    const T* ret = this->pget_array<T>(this->offset, count);
    if (advance) {
      this->offset += count * sizeof(T);
    }
    return ret;
  }

  template <typename T>
  std::span<const T> pget_span(size_t offset, size_t count) const {
    return {this->pget_array<T>(offset, count), count};
  }
  template <typename T>
  std::span<const T> get_span(size_t count, bool advance = true) {
    auto ret = this->pget_span<T>(this->offset, count);
    if (advance) {
      this->offset += count * sizeof(T);
    }
    return ret;
  }

  inline uint8_t get_u8(bool advance = true) { return this->get<uint8_t>(advance); }
  inline int8_t get_s8(bool advance = true) { return this->get<int8_t>(advance); }
  inline uint8_t pget_u8(size_t offset) const { return this->pget<uint8_t>(offset); }
  inline int8_t pget_s8(size_t offset) const { return this->pget<int8_t>(offset); }

  inline uint16_t get_u16b(bool advance = true) { return this->get<be_uint16_t>(advance); }
  inline uint16_t get_u16l(bool advance = true) { return this->get<le_uint16_t>(advance); }
  inline int16_t get_s16b(bool advance = true) { return this->get<be_int16_t>(advance); }
  inline int16_t get_s16l(bool advance = true) { return this->get<le_int16_t>(advance); }
  inline uint16_t pget_u16b(size_t offset) const { return this->pget<be_uint16_t>(offset); }
  inline uint16_t pget_u16l(size_t offset) const { return this->pget<le_uint16_t>(offset); }
  inline int16_t pget_s16b(size_t offset) const { return this->pget<be_int16_t>(offset); }
  inline int16_t pget_s16l(size_t offset) const { return this->pget<le_int16_t>(offset); }

  inline uint32_t get_u32b(bool advance = true) { return this->get<be_uint32_t>(advance); }
  inline uint32_t get_u32l(bool advance = true) { return this->get<le_uint32_t>(advance); }
  inline int32_t get_s32b(bool advance = true) { return this->get<be_int32_t>(advance); }
  inline int32_t get_s32l(bool advance = true) { return this->get<le_int32_t>(advance); }
  inline uint32_t pget_u32b(size_t offset) const { return this->pget<be_uint32_t>(offset); }
  inline uint32_t pget_u32l(size_t offset) const { return this->pget<le_uint32_t>(offset); }
  inline int32_t pget_s32b(size_t offset) const { return this->pget<be_int32_t>(offset); }
  inline int32_t pget_s32l(size_t offset) const { return this->pget<le_int32_t>(offset); }

  inline uint64_t get_u64b(bool advance = true) { return this->get<be_uint64_t>(advance); }
  inline uint64_t get_u64l(bool advance = true) { return this->get<le_uint64_t>(advance); }
  inline int64_t get_s64b(bool advance = true) { return this->get<be_int64_t>(advance); }
  inline int64_t get_s64l(bool advance = true) { return this->get<le_int64_t>(advance); }
  inline uint64_t pget_u64b(size_t offset) const { return this->pget<be_uint64_t>(offset); }
  inline uint64_t pget_u64l(size_t offset) const { return this->pget<le_uint64_t>(offset); }
  inline int64_t pget_s64b(size_t offset) const { return this->pget<be_int64_t>(offset); }
  inline int64_t pget_s64l(size_t offset) const { return this->pget<le_int64_t>(offset); }

  inline float get_f32b(bool advance = true) { return this->get<be_float>(advance); }
  inline float get_f32l(bool advance = true) { return this->get<le_float>(advance); }
  inline float pget_f32b(size_t offset) const { return this->pget<be_float>(offset); }
  inline float pget_f32l(size_t offset) const { return this->pget<le_float>(offset); }

  inline double get_f64b(bool advance = true) { return this->get<be_double>(advance); }
  inline double get_f64l(bool advance = true) { return this->get<le_double>(advance); }
  inline double pget_f64b(size_t offset) const { return this->pget<be_double>(offset); }
  inline double pget_f64l(size_t offset) const { return this->pget<le_double>(offset); }

  inline uint32_t get_u24b(bool advance = true) {
    uint32_t ret = this->pget_u24b(this->offset);
    if (advance) {
      this->offset += 3;
    }
    return ret;
  }
  inline uint32_t get_u24l(bool advance = true) {
    uint32_t ret = this->pget_u24l(this->offset);
    if (advance) {
      this->offset += 3;
    }
    return ret;
  }
  inline int32_t get_s24b(bool advance = true) { return ext24(this->get_u24b(advance)); }
  inline int32_t get_s24l(bool advance = true) { return ext24(this->get_u24l(advance)); }

  inline uint32_t pget_u24b(size_t offset) const {
    if (offset + 3 > this->length) {
      throw std::out_of_range("end of string");
    }
    return (this->data[offset] << 16) | (this->data[offset + 1] << 8) | this->data[offset + 2];
  }
  inline uint32_t pget_u24l(size_t offset) const {
    if (offset + 3 > this->length) {
      throw std::out_of_range("end of string");
    }
    return this->data[offset] | (this->data[offset + 1] << 8) | (this->data[offset + 2] << 16);
  }
  inline int32_t pget_s24b(size_t offset) const { return ext24(this->pget_u24b(offset)); }
  inline int32_t pget_s24l(size_t offset) const { return ext24(this->pget_u24l(offset)); }

  inline uint64_t get_u48b(bool advance = true) {
    uint64_t ret = this->pget_u48b(this->offset);
    if (advance) {
      this->offset += 6;
    }
    return ret;
  }
  inline uint64_t get_u48l(bool advance = true) {
    uint64_t ret = this->pget_u48l(this->offset);
    if (advance) {
      this->offset += 6;
    }
    return ret;
  }
  inline int64_t get_s48b(bool advance = true) { return ext48(this->get_u48b(advance)); }
  inline int64_t get_s48l(bool advance = true) { return ext48(this->get_u48l(advance)); }
  inline uint64_t pget_u48b(size_t offset) const {
    if (offset + 6 > this->length) {
      throw std::out_of_range("end of string");
    }
    return (static_cast<uint64_t>(this->data[offset]) << 40) |
        (static_cast<uint64_t>(this->data[offset + 1]) << 32) |
        (static_cast<uint64_t>(this->data[offset + 2]) << 24) |
        (static_cast<uint64_t>(this->data[offset + 3]) << 16) |
        (static_cast<uint64_t>(this->data[offset + 4]) << 8) |
        (static_cast<uint64_t>(this->data[offset + 5]));
  }
  inline uint64_t pget_u48l(size_t offset) const {
    if (offset + 6 > this->length) {
      throw std::out_of_range("end of string");
    }
    return (static_cast<uint64_t>(this->data[offset])) |
        (static_cast<uint64_t>(this->data[offset + 1]) << 8) |
        (static_cast<uint64_t>(this->data[offset + 2]) << 16) |
        (static_cast<uint64_t>(this->data[offset + 3]) << 24) |
        (static_cast<uint64_t>(this->data[offset + 4]) << 32) |
        (static_cast<uint64_t>(this->data[offset + 5]) << 40);
  }
  inline int64_t pget_s48b(size_t offset) const { return ext48(this->pget_u48b(offset)); }
  inline int64_t pget_s48l(size_t offset) const { return ext48(this->pget_u48l(offset)); }

  std::string_view get_line(bool advance = true);

  std::string_view get_cstr(bool advance = true);
  std::string_view pget_cstr(size_t offset) const;

private:
  std::shared_ptr<std::string> owned_data;
  const uint8_t* data;
  size_t length;
  size_t offset;
};

struct DataSegmentReader {
  struct DataSegment {
    const uint8_t* data = nullptr;
    size_t size = 0;
    DataSegment* next_seg = nullptr;
  };

  struct Pointer {
    // Invariant: either seg == nullptr or offset < seg->size
    DataSegment* seg = nullptr;
    size_t offset = 0;

    Pointer() = default;
    inline Pointer(DataSegment* seg, size_t offset) : seg(seg), offset(offset) {
      this->advance(0); // Skip any empty segments at the beginning of the chain
    }

    inline bool eof() const {
      return (this->seg == nullptr);
    }

    void advance(size_t distance);

    // "Reads" without copying any data. Returns null if span crosses a segment boundary; caller must check for this
    inline const void* read_fast(size_t size) const {
      return (this->offset + size <= this->seg->size) ? (this->seg->data + this->offset) : nullptr;
    }

    // Reads by copying the data; generally only use this if read_fast returned null
    std::string read_slow(size_t size) const;

    inline uint8_t operator*() const {
      return *reinterpret_cast<const uint8_t*>(this->seg->data + this->offset);
    }
    inline Pointer& operator++() {
      this->advance(1);
      return *this;
    }
    inline Pointer operator++(int) {
      Pointer ret = *this;
      this->advance(1);
      return ret;
    }

    inline uint8_t get_u8() {
      uint8_t ret = **this;
      this->advance(1);
      return ret;
    }
  };

  DataSegment* first_seg = nullptr;
  DataSegment* last_seg = nullptr;
  size_t total_size = 0;

  DataSegmentReader() = default;
  inline DataSegmentReader(const void* data, size_t size) {
    this->add_segment(data, size);
  }
  inline DataSegmentReader(std::string_view sv) : DataSegmentReader(sv.data(), sv.size()) {}
  inline DataSegmentReader(const StringReader& r) : DataSegmentReader(r.all()) {}
  inline DataSegmentReader(const struct iovec* iovs, size_t num_iovs) {
    for (size_t z = 0; z < num_iovs; z++) {
      this->add_segment(iovs[z].iov_base, iovs[z].iov_len);
    }
  }
  DataSegmentReader(const DataSegmentReader& other);
  DataSegmentReader(DataSegmentReader&& other);
  DataSegmentReader& operator=(const DataSegmentReader& other);
  DataSegmentReader& operator=(DataSegmentReader&& other);
  ~DataSegmentReader();

  void add_segment(const void* data, size_t size);
  void clear_all();

  inline Pointer begin() const {
    return Pointer{this->first_seg, 0};
  }
  inline Pointer ptr_for_offset(size_t offset) const {
    Pointer ret{this->first_seg, 0};
    ret.advance(offset);
    return ret;
  }
  inline size_t size() const {
    return this->total_size;
  }
};

class StringWriter {
public:
  StringWriter() = default;
  ~StringWriter() = default;

  void reset();

  inline void extend_to(size_t size, char v = '\0') {
    this->contents.resize(size, v);
  }
  inline void extend_by(size_t size, char v = '\0') {
    this->contents.resize(this->contents.size() + size, v);
  }

  void write(const void* data, size_t size);
  void write(std::string_view data);

  template <typename T>
  void put(const T& v) {
    this->contents.append(reinterpret_cast<const char*>(&v), sizeof(v));
  }

  template <typename T>
  void pput(size_t offset, const T& v) {
    if (offset + sizeof(T) > this->contents.size()) {
      this->contents.resize(offset + sizeof(T), '\0');
    }
    memcpy(this->contents.data() + offset, &v, sizeof(v));
  }

  inline void put_u8(uint8_t v) { this->put<uint8_t>(v); }
  inline void put_s8(int8_t v) { this->put<int8_t>(v); }
  inline void put_u16(uint16_t v) { this->put<uint16_t>(v); }
  inline void put_s16(int16_t v) { this->put<int16_t>(v); }
  inline void put_u32(uint32_t v) { this->put<uint32_t>(v); }
  inline void put_s32(int32_t v) { this->put<int32_t>(v); }
  inline void put_u64(uint64_t v) { this->put<uint64_t>(v); }
  inline void put_s64(int64_t v) { this->put<int64_t>(v); }
  inline void put_f32(float v) { this->put<float>(v); }
  inline void put_f64(double v) { this->put<double>(v); }

  inline void put_u16r(uint16_t v) { this->put<re_uint16_t>(v); }
  inline void put_s16r(int16_t v) { this->put<re_int16_t>(v); }
  inline void put_u32r(uint32_t v) { this->put<re_uint32_t>(v); }
  inline void put_s32r(int32_t v) { this->put<re_int32_t>(v); }
  inline void put_u64r(uint64_t v) { this->put<re_uint64_t>(v); }
  inline void put_s64r(int64_t v) { this->put<re_int64_t>(v); }
  inline void put_f32r(float v) { this->put<re_float>(v); }
  inline void put_f64r(double v) { this->put<re_double>(v); }

  inline void put_u16b(uint16_t v) { this->put<be_uint16_t>(v); }
  inline void put_s16b(int16_t v) { this->put<be_int16_t>(v); }
  inline void put_u32b(uint32_t v) { this->put<be_uint32_t>(v); }
  inline void put_s32b(int32_t v) { this->put<be_int32_t>(v); }
  inline void put_u64b(uint64_t v) { this->put<be_uint64_t>(v); }
  inline void put_s64b(int64_t v) { this->put<be_int64_t>(v); }
  inline void put_f32b(float v) { this->put<be_float>(v); }
  inline void put_f64b(double v) { this->put<be_double>(v); }

  inline void put_u16l(uint16_t v) { this->put<le_uint16_t>(v); }
  inline void put_s16l(int16_t v) { this->put<le_int16_t>(v); }
  inline void put_u32l(uint32_t v) { this->put<le_uint32_t>(v); }
  inline void put_s32l(int32_t v) { this->put<le_int32_t>(v); }
  inline void put_u64l(uint64_t v) { this->put<le_uint64_t>(v); }
  inline void put_s64l(int64_t v) { this->put<le_int64_t>(v); }
  inline void put_f32l(float v) { this->put<le_float>(v); }
  inline void put_f64l(double v) { this->put<le_double>(v); }

  inline void pput_u8(size_t offset, uint8_t v) { this->pput<uint8_t>(offset, v); }
  inline void pput_s8(size_t offset, int8_t v) { this->pput<int8_t>(offset, v); }
  inline void pput_u16(size_t offset, uint16_t v) { this->pput<uint16_t>(offset, v); }
  inline void pput_s16(size_t offset, int16_t v) { this->pput<int16_t>(offset, v); }
  inline void pput_u32(size_t offset, uint32_t v) { this->pput<uint32_t>(offset, v); }
  inline void pput_s32(size_t offset, int32_t v) { this->pput<int32_t>(offset, v); }
  inline void pput_u64(size_t offset, uint64_t v) { this->pput<uint64_t>(offset, v); }
  inline void pput_s64(size_t offset, int64_t v) { this->pput<int64_t>(offset, v); }
  inline void pput_f32(size_t offset, float v) { this->pput<float>(offset, v); }
  inline void pput_f64(size_t offset, double v) { this->pput<double>(offset, v); }

  inline void pput_u16r(size_t offset, uint16_t v) { this->pput<re_uint16_t>(offset, v); }
  inline void pput_s16r(size_t offset, int16_t v) { this->pput<re_int16_t>(offset, v); }
  inline void pput_u32r(size_t offset, uint32_t v) { this->pput<re_uint32_t>(offset, v); }
  inline void pput_s32r(size_t offset, int32_t v) { this->pput<re_int32_t>(offset, v); }
  inline void pput_u64r(size_t offset, uint64_t v) { this->pput<re_uint64_t>(offset, v); }
  inline void pput_s64r(size_t offset, int64_t v) { this->pput<re_int64_t>(offset, v); }
  inline void pput_f32r(size_t offset, float v) { this->pput<re_float>(offset, v); }
  inline void pput_f64r(size_t offset, double v) { this->pput<re_double>(offset, v); }

  inline void pput_u16b(size_t offset, uint16_t v) { this->pput<be_uint16_t>(offset, v); }
  inline void pput_s16b(size_t offset, int16_t v) { this->pput<be_int16_t>(offset, v); }
  inline void pput_u32b(size_t offset, uint32_t v) { this->pput<be_uint32_t>(offset, v); }
  inline void pput_s32b(size_t offset, int32_t v) { this->pput<be_int32_t>(offset, v); }
  inline void pput_u64b(size_t offset, uint64_t v) { this->pput<be_uint64_t>(offset, v); }
  inline void pput_s64b(size_t offset, int64_t v) { this->pput<be_int64_t>(offset, v); }
  inline void pput_f32b(size_t offset, float v) { this->pput<be_float>(offset, v); }
  inline void pput_f64b(size_t offset, double v) { this->pput<be_double>(offset, v); }

  inline void pput_u16l(size_t offset, uint16_t v) { this->pput<le_uint16_t>(offset, v); }
  inline void pput_s16l(size_t offset, int16_t v) { this->pput<le_int16_t>(offset, v); }
  inline void pput_u32l(size_t offset, uint32_t v) { this->pput<le_uint32_t>(offset, v); }
  inline void pput_s32l(size_t offset, int32_t v) { this->pput<le_int32_t>(offset, v); }
  inline void pput_u64l(size_t offset, uint64_t v) { this->pput<le_uint64_t>(offset, v); }
  inline void pput_s64l(size_t offset, int64_t v) { this->pput<le_int64_t>(offset, v); }
  inline void pput_f32l(size_t offset, float v) { this->pput<le_float>(offset, v); }
  inline void pput_f64l(size_t offset, double v) { this->pput<le_double>(offset, v); }

  inline size_t size() const {
    return this->contents.size();
  }
  inline void* data() {
    return this->contents.data();
  }
  inline const void* data() const {
    return this->contents.data();
  }
  inline std::string& str() {
    return this->contents;
  }
  inline std::string_view str() const {
    return this->contents;
  }

private:
  std::string contents;
};

class BufferWriter {
public:
  BufferWriter(void* buf, size_t buf_size) : buf(reinterpret_cast<uint8_t*>(buf)), buf_size(buf_size), offset(0) {}
  ~BufferWriter() = default;

  inline void pwrite(size_t offset, const void* data, size_t size) {
    if (offset + size > this->buf_size) {
      throw std::runtime_error("Offset out of bounds");
    }
    memcpy(this->buf + offset, data, size);
  }
  inline void pwrite(size_t offset, std::string_view data) {
    this->pwrite(offset, data.data(), data.size());
  }

  inline void write(const void* data, size_t size) {
    this->pwrite(this->offset, data, size);
    this->offset += size;
  }
  inline void write(std::string_view data) {
    this->write(data.data(), data.size());
  }

  template <typename T>
  void put(const T& v) {
    this->write(&v, sizeof(v));
  }
  template <typename T>
  void pput(size_t offset, const T& v) {
    this->pwrite(offset, &v, sizeof(v));
  }

  inline void put_u8(uint8_t v) { this->put<uint8_t>(v); }
  inline void put_s8(int8_t v) { this->put<int8_t>(v); }
  inline void put_u16(uint16_t v) { this->put<uint16_t>(v); }
  inline void put_s16(int16_t v) { this->put<int16_t>(v); }
  inline void put_u32(uint32_t v) { this->put<uint32_t>(v); }
  inline void put_s32(int32_t v) { this->put<int32_t>(v); }
  inline void put_u64(uint64_t v) { this->put<uint64_t>(v); }
  inline void put_s64(int64_t v) { this->put<int64_t>(v); }
  inline void put_f32(float v) { this->put<float>(v); }
  inline void put_f64(double v) { this->put<double>(v); }

  inline void put_u16r(uint16_t v) { this->put<re_uint16_t>(v); }
  inline void put_s16r(int16_t v) { this->put<re_int16_t>(v); }
  inline void put_u32r(uint32_t v) { this->put<re_uint32_t>(v); }
  inline void put_s32r(int32_t v) { this->put<re_int32_t>(v); }
  inline void put_u64r(uint64_t v) { this->put<re_uint64_t>(v); }
  inline void put_s64r(int64_t v) { this->put<re_int64_t>(v); }
  inline void put_f32r(float v) { this->put<re_float>(v); }
  inline void put_f64r(double v) { this->put<re_double>(v); }

  inline void put_u16b(uint16_t v) { this->put<be_uint16_t>(v); }
  inline void put_s16b(int16_t v) { this->put<be_int16_t>(v); }
  inline void put_u32b(uint32_t v) { this->put<be_uint32_t>(v); }
  inline void put_s32b(int32_t v) { this->put<be_int32_t>(v); }
  inline void put_u64b(uint64_t v) { this->put<be_uint64_t>(v); }
  inline void put_s64b(int64_t v) { this->put<be_int64_t>(v); }
  inline void put_f32b(float v) { this->put<be_float>(v); }
  inline void put_f64b(double v) { this->put<be_double>(v); }

  inline void put_u16l(uint16_t v) { this->put<le_uint16_t>(v); }
  inline void put_s16l(int16_t v) { this->put<le_int16_t>(v); }
  inline void put_u32l(uint32_t v) { this->put<le_uint32_t>(v); }
  inline void put_s32l(int32_t v) { this->put<le_int32_t>(v); }
  inline void put_u64l(uint64_t v) { this->put<le_uint64_t>(v); }
  inline void put_s64l(int64_t v) { this->put<le_int64_t>(v); }
  inline void put_f32l(float v) { this->put<le_float>(v); }
  inline void put_f64l(double v) { this->put<le_double>(v); }

  inline void pput_u8(size_t offset, uint8_t v) { this->pput<uint8_t>(offset, v); }
  inline void pput_s8(size_t offset, int8_t v) { this->pput<int8_t>(offset, v); }
  inline void pput_u16(size_t offset, uint16_t v) { this->pput<uint16_t>(offset, v); }
  inline void pput_s16(size_t offset, int16_t v) { this->pput<int16_t>(offset, v); }
  inline void pput_u32(size_t offset, uint32_t v) { this->pput<uint32_t>(offset, v); }
  inline void pput_s32(size_t offset, int32_t v) { this->pput<int32_t>(offset, v); }
  inline void pput_u64(size_t offset, uint64_t v) { this->pput<uint64_t>(offset, v); }
  inline void pput_s64(size_t offset, int64_t v) { this->pput<int64_t>(offset, v); }
  inline void pput_f32(size_t offset, float v) { this->pput<float>(offset, v); }
  inline void pput_f64(size_t offset, double v) { this->pput<double>(offset, v); }

  inline void pput_u16r(size_t offset, uint16_t v) { this->pput<re_uint16_t>(offset, v); }
  inline void pput_s16r(size_t offset, int16_t v) { this->pput<re_int16_t>(offset, v); }
  inline void pput_u32r(size_t offset, uint32_t v) { this->pput<re_uint32_t>(offset, v); }
  inline void pput_s32r(size_t offset, int32_t v) { this->pput<re_int32_t>(offset, v); }
  inline void pput_u64r(size_t offset, uint64_t v) { this->pput<re_uint64_t>(offset, v); }
  inline void pput_s64r(size_t offset, int64_t v) { this->pput<re_int64_t>(offset, v); }
  inline void pput_f32r(size_t offset, float v) { this->pput<re_float>(offset, v); }
  inline void pput_f64r(size_t offset, double v) { this->pput<re_double>(offset, v); }

  inline void pput_u16b(size_t offset, uint16_t v) { this->pput<be_uint16_t>(offset, v); }
  inline void pput_s16b(size_t offset, int16_t v) { this->pput<be_int16_t>(offset, v); }
  inline void pput_u32b(size_t offset, uint32_t v) { this->pput<be_uint32_t>(offset, v); }
  inline void pput_s32b(size_t offset, int32_t v) { this->pput<be_int32_t>(offset, v); }
  inline void pput_u64b(size_t offset, uint64_t v) { this->pput<be_uint64_t>(offset, v); }
  inline void pput_s64b(size_t offset, int64_t v) { this->pput<be_int64_t>(offset, v); }
  inline void pput_f32b(size_t offset, float v) { this->pput<be_float>(offset, v); }
  inline void pput_f64b(size_t offset, double v) { this->pput<be_double>(offset, v); }

  inline void pput_u16l(size_t offset, uint16_t v) { this->pput<le_uint16_t>(offset, v); }
  inline void pput_s16l(size_t offset, int16_t v) { this->pput<le_int16_t>(offset, v); }
  inline void pput_u32l(size_t offset, uint32_t v) { this->pput<le_uint32_t>(offset, v); }
  inline void pput_s32l(size_t offset, int32_t v) { this->pput<le_int32_t>(offset, v); }
  inline void pput_u64l(size_t offset, uint64_t v) { this->pput<le_uint64_t>(offset, v); }
  inline void pput_s64l(size_t offset, int64_t v) { this->pput<le_int64_t>(offset, v); }
  inline void pput_f32l(size_t offset, float v) { this->pput<le_float>(offset, v); }
  inline void pput_f64l(size_t offset, double v) { this->pput<le_double>(offset, v); }

private:
  uint8_t* buf;
  size_t buf_size;
  size_t offset;
};

class BlockStringWriter {
public:
  BlockStringWriter() = default;
  ~BlockStringWriter() = default;

  void write(const void* data, size_t size);
  void write(std::string_view data);
  void add(std::string&& data);

  template <typename T>
  void put(const T& v) {
    this->write(&v, sizeof(v));
  }

  std::string close(const char* separator = "");

  template <typename... ArgTs>
  void write_fmt(std::format_string<ArgTs...> fmt, ArgTs&&... args) {
    this->write(std::format(fmt, std::forward<ArgTs>(args)...));
  }

private:
  std::deque<std::string> blocks;
};

template <typename T>
class StringBuffer : std::string {
public:
  StringBuffer(size_t size = sizeof(T)) : std::string(size, '\0') {}
  virtual ~StringBuffer() = default;

  T* buffer() {
    return reinterpret_cast<T*>(this->data());
  }
};

template <typename T>
T* data_at(std::string& s, size_t offset = 0) {
  return reinterpret_cast<T*>(s.data() + offset);
}

size_t count_zeroes(const void* vdata, size_t size, size_t stride = 1);

bool print_text_diff(FILE* stream, std::string_view a, std::string_view b, bool use_color, size_t context_lines = 3);
bool print_binary_diff(
    FILE* stream,
    const void* data1v,
    size_t size1,
    const void* data2v,
    size_t size2,
    bool use_color,
    size_t context_lines = 3,
    uint64_t base_offset = 0);

enum FormatDataFlags {
  USE_COLOR = 0x0001, // Force color output (for diffs and non-ASCII)
  PRINT_ASCII = 0x0002, // Print ASCII view on the right
  COLLAPSE_ZERO_LINES = 0x0020, // Skip lines of all zeroes
  SKIP_SEPARATOR = 0x0040, // Instead of " | ", print just " "
  OFFSET_8_BITS = 0x0100, // Always use 2 hex digits in offset column
  OFFSET_16_BITS = 0x0200, // Always use 4 hex digits in offset column
  OFFSET_32_BITS = 0x0400, // Always use 8 hex digits in offset column
  OFFSET_64_BITS = 0x0800, // Always use 16 hex digits in offset column
};

constexpr uint64_t DEFAULT_FORMAT_DATA_FLAGS = FormatDataFlags::PRINT_ASCII;

template <typename T>
concept WriteFn = ::std::invocable<T, const void*, size_t>;
template <typename T>
concept DataReader = requires(T r) {
  { r.get_u8() } -> std::convertible_to<uint8_t>;
  { r.size() } -> std::convertible_to<size_t>;
};

// Abstract cases of format_data (with arbitrary reader types)

template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    const DataSegmentReader& data_r,
    uint64_t start_address,
    const DataSegmentReader& prev_r,
    const DataSegmentReader& censor_r,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  union LineData {
    char c[0x10];
    uint8_t u8[0x10];
    uint16_t u16[8];
    uint32_t u32[4];
    uint64_t u64[2];
    float f32[4];
    double f64[2];
    be_uint16_t u16b[8];
    be_uint32_t u32b[4];
    be_uint64_t u64b[2];
    be_float f32b[4];
    be_double f64b[2];
    le_uint16_t u16l[8];
    le_uint32_t u32l[4];
    le_uint64_t u64l[2];
    le_float f32l[4];
    le_double f64l[2];
  };
  static_assert(sizeof(LineData) == 0x10, "LineData is not 16 bytes");

  auto data_ptr = data_r.begin();
  if (data_ptr.eof()) {
    return;
  }
  auto prev_ptr = prev_r.begin();
  auto censor_ptr = censor_r.begin();

  uint64_t end_address = start_address + data_r.size();

  int addr_width_digits;
  if (flags & FormatDataFlags::OFFSET_8_BITS) {
    addr_width_digits = 2;
  } else if (flags & FormatDataFlags::OFFSET_16_BITS) {
    addr_width_digits = 4;
  } else if (flags & FormatDataFlags::OFFSET_32_BITS) {
    addr_width_digits = 8;
  } else if (flags & FormatDataFlags::OFFSET_64_BITS) {
    addr_width_digits = 16;
  } else if (end_address > 0x100000000) {
    addr_width_digits = 16;
  } else if (end_address > 0x10000) {
    addr_width_digits = 8;
  } else if (end_address > 0x100) {
    addr_width_digits = 4;
  } else {
    addr_width_digits = 2;
  }

  bool use_color = flags & FormatDataFlags::USE_COLOR;
  bool print_ascii = flags & FormatDataFlags::PRINT_ASCII;
  bool collapse_zero_lines = flags & FormatDataFlags::COLLAPSE_ZERO_LINES;
  bool skip_separator = flags & FormatDataFlags::SKIP_SEPARATOR;

  LineData line_data;
  LineData prev_data;
  LineData censor_data;
  for (uint64_t line_start_address = start_address & (~0x0F);
      line_start_address < end_address;
      line_start_address += 0x10) {

    // Find the boundaries of the current line
    uint64_t line_end_address = line_start_address + 0x10;
    uint8_t line_invalid_start_bytes = std::max<int64_t>(start_address - line_start_address, 0);
    uint8_t line_invalid_end_bytes = std::max<int64_t>(line_end_address - end_address, 0);
    uint8_t line_bytes = 0x10 - line_invalid_end_bytes - line_invalid_start_bytes;

    // Read the data, previous, and censor for this line
    for (size_t z = 0; z < line_bytes; z++) {
      uint8_t data_v = data_ptr.get_u8();
      line_data.u8[z + line_invalid_start_bytes] = data_v;
      prev_data.u8[z + line_invalid_start_bytes] = prev_ptr.eof() ? data_v : prev_ptr.get_u8();
      censor_data.u8[z + line_invalid_start_bytes] = censor_ptr.eof() ? 0 : censor_ptr.get_u8();
    }

    // If the line is all zeroes, matches the previous, and is not censored, hide it
    if (collapse_zero_lines && (line_start_address > start_address) && (line_end_address < end_address) &&
        (line_data.u64[0] == 0) && (line_data.u64[1] == 0) &&
        (prev_data.u64[0] == 0) && (prev_data.u64[1] == 0) &&
        (censor_data.u64[0] == 0) && (censor_data.u64[1] == 0)) {
      continue;
    }

    std::string line = std::format("{:0>{}X}{}", line_start_address, addr_width_digits, skip_separator ? "" : " |");
    write_data(line.data(), line.size());

    {
      size_t x = 0;
      for (; x < line_invalid_start_bytes; x++) {
        write_data("   ", 3);
      }
      for (; x < static_cast<size_t>(0x10 - line_invalid_end_bytes); x++) {
        uint8_t current_value = line_data.u8[x];
        uint8_t previous_value = prev_data.u8[x];
        uint8_t censor_value = censor_data.u8[x];

        if (censor_value) {
          write_data(" --", 3);
        } else {
          TerminalFormatGuard<WriteFnT, TerminalFormat::FG_RED, TerminalFormat::BOLD> g(
              write_data, use_color && (previous_value != current_value));
          std::string field = std::format(" {:02X}", current_value);
          write_data(field.data(), field.size());
        }
      }
      for (; x < 0x10; x++) {
        write_data("   ", 3);
      }
    }

    if (print_ascii) {
      write_data(" | ", skip_separator ? 1 : 3);

      size_t x = 0;
      for (; x < line_invalid_start_bytes; x++) {
        write_data(" ", 1);
      }
      for (; x < static_cast<size_t>(0x10 - line_invalid_end_bytes); x++) {
        uint8_t current_value = line_data.u8[x];
        uint8_t previous_value = prev_data.u8[x];
        uint8_t censor_value = censor_data.u8[x];

        if (censor_value) {
          write_data("-", 1);
        } else {
          TerminalFormatGuard<WriteFnT, TerminalFormat::FG_RED, TerminalFormat::BOLD> g1(
              write_data, use_color && (previous_value != current_value));
          if ((current_value < 0x20) || (current_value >= 0x7F)) {
            TerminalFormatGuard<WriteFnT, TerminalFormat::INVERSE> g2(write_data, use_color);
            write_data(" ", 1);
          } else {
            write_data(&current_value, 1);
          }
        }
      }
      for (; x < 0x10; x++) {
        write_data(" ", 1);
      }
    }

    write_data("\n", 1);
  }
}

template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    const DataSegmentReader& data_r,
    uint64_t start_address,
    const DataSegmentReader& prev_r,
    uint64_t flags) {
  return format_data_custom(write_data, data_r, start_address, prev_r, DataSegmentReader(), flags);
}
template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data, const DataSegmentReader& data_r, uint64_t start_address, uint64_t flags) {
  return format_data_custom(write_data, data_r, start_address, DataSegmentReader(), DataSegmentReader(), flags);
}

// Concrete cases of format_data_custom

template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    const struct iovec* iovs,
    size_t num_iovs,
    uint64_t start_address,
    const struct iovec* prev_iovs,
    size_t num_prev_iovs,
    const struct iovec* censor_iovs,
    size_t num_censor_iovs,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, DataSegmentReader(iovs, num_iovs), start_address,
      DataSegmentReader(prev_iovs, num_prev_iovs), DataSegmentReader(censor_iovs, num_censor_iovs), flags);
}
template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    const struct iovec* iovs,
    size_t num_iovs,
    uint64_t start_address,
    const struct iovec* prev_iovs,
    size_t num_prev_iovs,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, DataSegmentReader(iovs, num_iovs), start_address,
      DataSegmentReader(prev_iovs, num_prev_iovs), StringReader(), flags);
}
template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    const struct iovec* iovs,
    size_t num_iovs,
    uint64_t start_address = 0,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, DataSegmentReader(iovs, num_iovs), start_address, StringReader(), StringReader(), flags);
}

template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    const void* data,
    size_t size,
    uint64_t start_address,
    const void* prev_data,
    size_t prev_size,
    const void* censor_data,
    size_t censor_size,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, StringReader(data, size), start_address, StringReader(prev_data, prev_size),
      StringReader(censor_data, censor_size), flags);
}
template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    const void* data,
    size_t size,
    uint64_t start_address,
    const void* prev_data,
    size_t prev_size,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, StringReader(data, size), start_address, StringReader(prev_data, prev_size),
      StringReader(), flags);
}
template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    const void* data,
    size_t size,
    uint64_t start_address = 0,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, StringReader(data, size), start_address, StringReader(), StringReader(), flags);
}

template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    std::string_view data,
    uint64_t start_address,
    std::string_view prev_data,
    std::string_view censor_data,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, StringReader(data), start_address, StringReader(prev_data), StringReader(censor_data),
      flags);
}
template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    std::string_view data,
    uint64_t start_address,
    std::string_view prev_data,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, StringReader(data), start_address, StringReader(prev_data), StringReader(), flags);
}
template <WriteFn WriteFnT>
void format_data_custom(
    WriteFnT& write_data,
    std::string_view data,
    uint64_t start_address = 0,
    uint64_t flags = DEFAULT_FORMAT_DATA_FLAGS) {
  format_data_custom(write_data, StringReader(data), start_address, StringReader(), StringReader(), flags);
}

template <typename... ArgTs>
std::string format_data(ArgTs... args) {
  StringWriter w;
  auto write_data = [&](const void* data, size_t size) {
    w.write(data, size);
  };
  format_data_custom(write_data, args...);
  return std::move(w.str());
}

template <typename... ArgTs>
void print_data(FILE* stream, ArgTs... args) {
  auto write_data = [&](const void* data, size_t size) {
    fwritex(stream, data, size);
  };
  format_data_custom(write_data, args...);
}

template <typename... ArgTs, size_t... Is>
requires(std::is_lvalue_reference_v<ArgTs> && ...)
void parse_positional_impl(const std::vector<std::string>& tokens, std::index_sequence<Is...>, ArgTs&&... args) {
  (
      [&tokens]<typename T>(T&& arg, size_t z) -> void {
        if constexpr (std::is_integral_v<std::remove_reference_t<T>> && !std::is_const_v<std::remove_reference_t<T>>) {
          if constexpr (std::is_signed_v<T>) {
            arg = std::stoll(tokens[z], nullptr, 0);
          } else {
            arg = std::stoull(tokens[z], nullptr, 0);
          }
        } else if constexpr (std::is_same_v<T, std::string&>) {
          arg = tokens[z];
        } else {
          if (tokens[z] != arg) {
            throw std::invalid_argument(std::format("Expected \"{}\" at position {}", arg, z));
          }
        }
      }.template operator()<ArgTs>(args, Is),
      ...);
}

template <typename StrT, typename... ArgTs>
requires((std::is_lvalue_reference_v<ArgTs>) && ...)
void parse_positional(const StrT& s, ArgTs&&... args) {
  auto tokens = split_context(s, ' ');
  if (tokens.size() != sizeof...(ArgTs)) {
    throw std::invalid_argument("Incorrect token count");
  }
  parse_positional_impl<ArgTs...>(tokens, std::index_sequence_for<ArgTs...>{}, args...);
}

template <typename StrT, typename... ArgTs>
requires((std::is_lvalue_reference_v<ArgTs>) && ...)
bool try_parse_positional(const StrT& s, ArgTs&&... args) {
  try {
    parse_positional<StrT, ArgTs...>(s, std::forward<ArgTs>(args)...);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

} // namespace phosg
