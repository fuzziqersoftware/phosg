#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <string>

#include "JSON.hh"
#include "UnitTest.hh"

enum JSONTestEnum {
  ONE = 1,
  TWO = 2,
  THREE = 3,
};

template <>
JSONTestEnum phosg::enum_for_name<JSONTestEnum>(const char* name) {
  if (!strcmp(name, "ONE")) {
    return JSONTestEnum::ONE;
  } else if (!strcmp(name, "TWO")) {
    return JSONTestEnum::TWO;
  } else if (!strcmp(name, "THREE")) {
    return JSONTestEnum::THREE;
  } else {
    throw std::runtime_error("invalid JSONTestEnum value");
  }
}

template <>
const char* phosg::name_for_enum<JSONTestEnum>(JSONTestEnum v) {
  switch (v) {
    case JSONTestEnum::ONE:
      return "ONE";
    case JSONTestEnum::TWO:
      return "TWO";
    case JSONTestEnum::THREE:
      return "THREE";
    default:
      throw std::invalid_argument("invalid JSONTestEnum value");
  }
}

int main(int, char**) {
  uint32_t hex_option = phosg::JSON::SerializeOption::HEX_INTEGERS;
  uint32_t format_option = phosg::JSON::SerializeOption::FORMAT;
  uint32_t expand_option = phosg::JSON::SerializeOption::EXPAND_LEAF_CONTAINERS;
  uint32_t one_char_trivial_option = phosg::JSON::SerializeOption::ONE_CHARACTER_TRIVIAL_CONSTANTS;

  phosg::log_info_f("-- construction");
  phosg::JSON orig_root = phosg::JSON::dict({
      {"null", nullptr},
      {"true", true},
      {"false", false},
      {"string0", ""},
      {"string1", "v"},
      {"string2", "no special chars"},
      {"string3", "omg \"\'\\\t\n"},
      {"int0", 0},
      {"int1", 134},
      {"int2", -3214},
      {"float0", 0.0},
      {"float1", 1.5},
      {"float2", -10.5},
      {"enum", JSONTestEnum::TWO},
      {"list0", phosg::JSON::list({})},
      {"list1", phosg::JSON::list({1})},
      {"dict0", phosg::JSON::dict()},
      {"dict1", phosg::JSON::dict({{"one", 1}})},
  });
  phosg::JSON root = phosg::JSON::dict({
      {"null", nullptr},
      {"true", true},
      {"false", false},
      {"string0", ""},
      {"string1", "v"},
      {"string2", "no special chars"},
      {"string3", "omg \"\'\\\t\n"},
      {"int0", 0},
      {"int1", 134},
      {"int2", -3214},
      {"float0", 0.0},
      {"float1", 1.5},
      {"float2", -10.5},
      {"enum", JSONTestEnum::TWO},
      {"list0", phosg::JSON::list()},
      {"list1", phosg::JSON::list({1})},
      {"dict0", phosg::JSON::dict()},
      {"dict1", phosg::JSON::dict({{"one", 1}})},
  });

  phosg::log_info_f("-- equality");
  expect_eq(root, orig_root);
  root.emplace("extra_item", 3);
  expect_ne(root, orig_root);

  phosg::log_info_f("-- int/float equality");
  expect(phosg::JSON(0).is_int());
  expect(phosg::JSON(3).is_int());
  expect(phosg::JSON(0.0).is_float());
  expect(phosg::JSON(3.0).is_float());
  expect_eq(phosg::JSON(3), phosg::JSON(3.0));
  expect_eq(phosg::JSON(0.0), phosg::JSON(0));
  expect_ne(phosg::JSON(true), phosg::JSON(1));

  {
    phosg::log_info_f("-- implicit unwrap operators");

    bool b = root.at("true").as_bool();
    expect_eq(b, true);
    b = root.at("false").as_bool();
    expect_eq(b, false);

    std::string s = root.at("string2").as_string();
    expect_eq(s, "no special chars");
    s = root.at("string1").as_string();
    expect_eq(s, "v");

    int i = root.at("int1").as_int();
    expect_eq(i, 134);
    i = root.at("int0").as_int();
    expect_eq(i, 0);

    double f = root.at("float1").as_float();
    expect_eq(f, 1.5);
    f = root.at("float0").as_float();
    expect_eq(f, 0.0);
  }

  {
    phosg::log_info_f("-- get_enum");
    phosg::JSON enum_root = phosg::JSON::dict({{"enum1", "ONE"}, {"enum3", "THREE"}});
    JSONTestEnum e = enum_root.get_enum("enum1", JSONTestEnum::TWO);
    expect_eq(e, JSONTestEnum::ONE);
    e = enum_root.get_enum("enum3", JSONTestEnum::TWO);
    expect_eq(e, JSONTestEnum::THREE);
    e = enum_root.get_enum("missing", JSONTestEnum::TWO);
    expect_eq(e, JSONTestEnum::TWO);
  }

  phosg::log_info_f("-- get_* with default value");
  expect_eq(root.get_bool("true", false), true);
  expect_eq(root.get_bool("missing", false), false);
  expect_eq(root.get_string("string0", "def"), "");
  expect_eq(root.get_string("missing", "def"), "def");
  expect_eq(root.get_int("int1", 246), 134);
  expect_eq(root.get_int("missing", 246), 246);
  expect_eq(root.get_float("float1", 3.0), 1.5);
  expect_eq(root.get_float("missing", 3.0), 3.0);

  phosg::log_info_f("-- get_* without default value");
  expect_eq(root.get_bool("true"), true);
  expect_raises(std::out_of_range, [&]() {
    root.get_bool("missing");
  });
  expect_eq(root.get_string("string0"), "");
  expect_raises(std::out_of_range, [&]() {
    root.get_string("missing");
  });
  expect_eq(root.at("int1"), 134);
  expect_raises(std::out_of_range, [&]() {
    root.get_int("missing");
  });
  expect_eq(root.at("float1"), 1.5);
  expect_raises(std::out_of_range, [&]() {
    root.get_float("missing");
  });

  phosg::log_info_f("-- null checks");
  expect_eq(root.at("null").is_null(), true);
  expect_eq(root.at("true").is_null(), false);
  expect_eq(root.at("false").is_null(), false);
  expect_eq(root.at("string0").is_null(), false);
  expect_eq(root.at("string1").is_null(), false);
  expect_eq(root.at("string2").is_null(), false);
  expect_eq(root.at("string3").is_null(), false);
  expect_eq(root.at("int0").is_null(), false);
  expect_eq(root.at("int1").is_null(), false);
  expect_eq(root.at("int2").is_null(), false);
  expect_eq(root.at("float0").is_null(), false);
  expect_eq(root.at("float1").is_null(), false);
  expect_eq(root.at("float2").is_null(), false);
  expect_eq(root.at("list0").is_null(), false);
  expect_eq(root.at("list1").is_null(), false);
  expect_eq(root.at("dict0").is_null(), false);
  expect_eq(root.at("dict1").is_null(), false);

  phosg::log_info_f("-- comparison shortcut operators (null vs. x)");
  expect_eq(root.at("null") == nullptr, true);
  expect_eq(root.at("null") != nullptr, false);
  expect_eq(root.at("null") == true, false);
  expect_eq(root.at("null") == false, false);
  expect_eq(root.at("null") != true, true);
  expect_eq(root.at("null") != false, true);
  expect_eq(root.at("null") == "nullptr", false);
  expect_eq(root.at("null") != "nullptr", true);
  expect_eq(root.at("null") < "nullptr", false);
  expect_eq(root.at("null") <= "nullptr", false);
  expect_eq(root.at("null") > "nullptr", false);
  expect_eq(root.at("null") >= "nullptr", false);
  expect_eq(root.at("null") == std::string("nullptr"), false);
  expect_eq(root.at("null") != std::string("nullptr"), true);
  expect_eq(root.at("null") < std::string("nullptr"), false);
  expect_eq(root.at("null") <= std::string("nullptr"), false);
  expect_eq(root.at("null") > std::string("nullptr"), false);
  expect_eq(root.at("null") >= std::string("nullptr"), false);
  expect_eq(root.at("null") == 7, false);
  expect_eq(root.at("null") != 7, true);
  expect_eq(root.at("null") < 7, false);
  expect_eq(root.at("null") <= 7, false);
  expect_eq(root.at("null") > 7, false);
  expect_eq(root.at("null") >= 7, false);
  expect_eq(root.at("null") == 7.0, false);
  expect_eq(root.at("null") != 7.0, true);
  expect_eq(root.at("null") < 7.0, false);
  expect_eq(root.at("null") <= 7.0, false);
  expect_eq(root.at("null") > 7.0, false);
  expect_eq(root.at("null") >= 7.0, false);
  expect_eq(root.at("null") == phosg::JSON::list({7}), false);
  expect_eq(root.at("null") != phosg::JSON::list({7}), true);
  expect_eq(root.at("null") < phosg::JSON::list({7}), false);
  expect_eq(root.at("null") <= phosg::JSON::list({7}), false);
  expect_eq(root.at("null") > phosg::JSON::list({7}), false);
  expect_eq(root.at("null") >= phosg::JSON::list({7}), false);
  expect_eq(root.at("null") == phosg::JSON::dict({{"seven", 7}}), false);
  expect_eq(root.at("null") != phosg::JSON::dict({{"seven", 7}}), true);

  phosg::log_info_f("-- comparison shortcut operators (bool vs. x)");
  expect_eq(root.at("true") == nullptr, false);
  expect_eq(root.at("true") != nullptr, true);
  expect_eq(root.at("true") == true, true);
  expect_eq(root.at("true") == false, false);
  expect_eq(root.at("true") != true, false);
  expect_eq(root.at("true") != false, true);
  expect_eq(root.at("true") == "nullptr", false);
  expect_eq(root.at("true") != "nullptr", true);
  expect_eq(root.at("true") < "nullptr", false);
  expect_eq(root.at("true") <= "nullptr", false);
  expect_eq(root.at("true") > "nullptr", false);
  expect_eq(root.at("true") >= "nullptr", false);
  expect_eq(root.at("true") == std::string("nullptr"), false);
  expect_eq(root.at("true") != std::string("nullptr"), true);
  expect_eq(root.at("true") < std::string("nullptr"), false);
  expect_eq(root.at("true") <= std::string("nullptr"), false);
  expect_eq(root.at("true") > std::string("nullptr"), false);
  expect_eq(root.at("true") >= std::string("nullptr"), false);
  expect_eq(root.at("true") == 7, false);
  expect_eq(root.at("true") != 7, true);
  expect_eq(root.at("true") < 7, false);
  expect_eq(root.at("true") <= 7, false);
  expect_eq(root.at("true") > 7, false);
  expect_eq(root.at("true") >= 7, false);
  expect_eq(root.at("true") == 7.0, false);
  expect_eq(root.at("true") != 7.0, true);
  expect_eq(root.at("true") < 7.0, false);
  expect_eq(root.at("true") <= 7.0, false);
  expect_eq(root.at("true") > 7.0, false);
  expect_eq(root.at("true") >= 7.0, false);
  expect_eq(root.at("true") == phosg::JSON::list({7}), false);
  expect_eq(root.at("true") != phosg::JSON::list({7}), true);
  expect_eq(root.at("true") < phosg::JSON::list({7}), false);
  expect_eq(root.at("true") <= phosg::JSON::list({7}), false);
  expect_eq(root.at("true") > phosg::JSON::list({7}), false);
  expect_eq(root.at("true") >= phosg::JSON::list({7}), false);
  expect_eq(root.at("true") == phosg::JSON::dict({{"seven", 7}}), false);
  expect_eq(root.at("true") != phosg::JSON::dict({{"seven", 7}}), true);

  phosg::log_info_f("-- comparison shortcut operators (string vs. x)");
  expect_eq(root.at("string1") == nullptr, false);
  expect_eq(root.at("string1") != nullptr, true);
  expect_eq(root.at("string1") == true, false);
  expect_eq(root.at("string1") == false, false);
  expect_eq(root.at("string1") != true, true);
  expect_eq(root.at("string1") != false, true);
  expect_eq(root.at("string1") == "v", true);
  expect_eq(root.at("string1") != "v", false);
  expect_eq(root.at("string1") < "v", false);
  expect_eq(root.at("string1") < "w", true);
  expect_eq(root.at("string1") <= "v", true);
  expect_eq(root.at("string1") <= "u", false);
  expect_eq(root.at("string1") > "v", false);
  expect_eq(root.at("string1") > "u", true);
  expect_eq(root.at("string1") >= "v", true);
  expect_eq(root.at("string1") >= "w", false);
  expect_eq(root.at("string1") == std::string("v"), true);
  expect_eq(root.at("string1") == std::string("w"), false);
  expect_eq(root.at("string1") != std::string("v"), false);
  expect_eq(root.at("string1") != std::string("w"), true);
  expect_eq(root.at("string1") < std::string("u"), false);
  expect_eq(root.at("string1") < std::string("v"), false);
  expect_eq(root.at("string1") < std::string("w"), true);
  expect_eq(root.at("string1") <= std::string("u"), false);
  expect_eq(root.at("string1") <= std::string("v"), true);
  expect_eq(root.at("string1") <= std::string("w"), true);
  expect_eq(root.at("string1") > std::string("u"), true);
  expect_eq(root.at("string1") > std::string("v"), false);
  expect_eq(root.at("string1") > std::string("w"), false);
  expect_eq(root.at("string1") >= std::string("u"), true);
  expect_eq(root.at("string1") >= std::string("v"), true);
  expect_eq(root.at("string1") >= std::string("w"), false);
  expect_eq(root.at("string1") == 7, false);
  expect_eq(root.at("string1") != 7, true);
  expect_eq(root.at("string1") < 7, false);
  expect_eq(root.at("string1") <= 7, false);
  expect_eq(root.at("string1") > 7, false);
  expect_eq(root.at("string1") >= 7, false);
  expect_eq(root.at("string1") == 7.0, false);
  expect_eq(root.at("string1") != 7.0, true);
  expect_eq(root.at("string1") < 7.0, false);
  expect_eq(root.at("string1") <= 7.0, false);
  expect_eq(root.at("string1") > 7.0, false);
  expect_eq(root.at("string1") >= 7.0, false);
  expect_eq(root.at("string1") == phosg::JSON::list({7}), false);
  expect_eq(root.at("string1") != phosg::JSON::list({7}), true);
  expect_eq(root.at("string1") < phosg::JSON::list({7}), false);
  expect_eq(root.at("string1") <= phosg::JSON::list({7}), false);
  expect_eq(root.at("string1") > phosg::JSON::list({7}), false);
  expect_eq(root.at("string1") >= phosg::JSON::list({7}), false);
  expect_eq(root.at("string1") == phosg::JSON::dict({{"seven", 7}}), false);
  expect_eq(root.at("string1") != phosg::JSON::dict({{"seven", 7}}), true);

  phosg::log_info_f("-- comparison shortcut operators (int vs. x)");
  expect_eq(root.at("int0") == nullptr, false);
  expect_eq(root.at("int0") != nullptr, true);
  expect_eq(root.at("int0") == true, false);
  expect_eq(root.at("int0") == false, false);
  expect_eq(root.at("int0") != true, true);
  expect_eq(root.at("int0") != false, true);
  expect_eq(root.at("int0") == "v", false);
  expect_eq(root.at("int0") != "v", true);
  expect_eq(root.at("int0") < "v", false);
  expect_eq(root.at("int0") <= "v", false);
  expect_eq(root.at("int0") > "v", false);
  expect_eq(root.at("int0") >= "v", false);
  expect_eq(root.at("int0") == std::string("nullptr"), false);
  expect_eq(root.at("int0") != std::string("nullptr"), true);
  expect_eq(root.at("int0") < std::string("nullptr"), false);
  expect_eq(root.at("int0") <= std::string("nullptr"), false);
  expect_eq(root.at("int0") > std::string("nullptr"), false);
  expect_eq(root.at("int0") >= std::string("nullptr"), false);
  expect_eq(root.at("int0") == 0, true);
  expect_eq(root.at("int0") == 1, false);
  expect_eq(root.at("int0") != 0, false);
  expect_eq(root.at("int0") != 1, true);
  expect_eq(root.at("int0") < 1, true);
  expect_eq(root.at("int0") < 0, false);
  expect_eq(root.at("int0") <= 0, true);
  expect_eq(root.at("int0") <= -1, false);
  expect_eq(root.at("int0") > -1, true);
  expect_eq(root.at("int0") > 0, false);
  expect_eq(root.at("int0") >= 0, true);
  expect_eq(root.at("int0") >= 1, false);
  expect_eq(root.at("int0") == 0.0, true);
  expect_eq(root.at("int0") == 1.0, false);
  expect_eq(root.at("int0") != 0.0, false);
  expect_eq(root.at("int0") != 1.0, true);
  expect_eq(root.at("int0") < 1.0, true);
  expect_eq(root.at("int0") < 0.0, false);
  expect_eq(root.at("int0") <= 0.0, true);
  expect_eq(root.at("int0") <= -1.0, false);
  expect_eq(root.at("int0") > -1.0, true);
  expect_eq(root.at("int0") > 0.0, false);
  expect_eq(root.at("int0") >= 0.0, true);
  expect_eq(root.at("int0") >= 1.0, false);
  expect_eq(root.at("int0") == phosg::JSON::list({0}), false);
  expect_eq(root.at("int0") != phosg::JSON::list({0}), true);
  expect_eq(root.at("int0") < phosg::JSON::list({0}), false);
  expect_eq(root.at("int0") <= phosg::JSON::list({0}), false);
  expect_eq(root.at("int0") > phosg::JSON::list({0}), false);
  expect_eq(root.at("int0") >= phosg::JSON::list({0}), false);
  expect_eq(root.at("int0") == phosg::JSON::dict({{"zero", 0}}), false);
  expect_eq(root.at("int0") != phosg::JSON::dict({{"zero", 0}}), true);

  phosg::log_info_f("-- comparison shortcut operators (float vs. x)");
  expect_eq(root.at("float0") == nullptr, false);
  expect_eq(root.at("float0") != nullptr, true);
  expect_eq(root.at("float0") == true, false);
  expect_eq(root.at("float0") == false, false);
  expect_eq(root.at("float0") != true, true);
  expect_eq(root.at("float0") != false, true);
  expect_eq(root.at("float0") == "v", false);
  expect_eq(root.at("float0") != "v", true);
  expect_eq(root.at("float0") < "v", false);
  expect_eq(root.at("float0") <= "v", false);
  expect_eq(root.at("float0") > "v", false);
  expect_eq(root.at("float0") >= "v", false);
  expect_eq(root.at("float0") == std::string("nullptr"), false);
  expect_eq(root.at("float0") != std::string("nullptr"), true);
  expect_eq(root.at("float0") < std::string("nullptr"), false);
  expect_eq(root.at("float0") <= std::string("nullptr"), false);
  expect_eq(root.at("float0") > std::string("nullptr"), false);
  expect_eq(root.at("float0") >= std::string("nullptr"), false);
  expect_eq(root.at("float0") == 0, true);
  expect_eq(root.at("float0") == 1, false);
  expect_eq(root.at("float0") != 0, false);
  expect_eq(root.at("float0") != 1, true);
  expect_eq(root.at("float0") < 1, true);
  expect_eq(root.at("float0") < 0, false);
  expect_eq(root.at("float0") <= 0, true);
  expect_eq(root.at("float0") <= -1, false);
  expect_eq(root.at("float0") > -1, true);
  expect_eq(root.at("float0") > 0, false);
  expect_eq(root.at("float0") >= 0, true);
  expect_eq(root.at("float0") >= 1, false);
  expect_eq(root.at("float0") == 0.0, true);
  expect_eq(root.at("float0") == 1.0, false);
  expect_eq(root.at("float0") != 0.0, false);
  expect_eq(root.at("float0") != 1.0, true);
  expect_eq(root.at("float0") < 1.0, true);
  expect_eq(root.at("float0") < 0.0, false);
  expect_eq(root.at("float0") <= 0.0, true);
  expect_eq(root.at("float0") <= -1.0, false);
  expect_eq(root.at("float0") > -1.0, true);
  expect_eq(root.at("float0") > 0.0, false);
  expect_eq(root.at("float0") >= 0.0, true);
  expect_eq(root.at("float0") >= 1.0, false);
  expect_eq(root.at("float0") == phosg::JSON::list({0}), false);
  expect_eq(root.at("float0") != phosg::JSON::list({0}), true);
  expect_eq(root.at("float0") < phosg::JSON::list({0}), false);
  expect_eq(root.at("float0") <= phosg::JSON::list({0}), false);
  expect_eq(root.at("float0") > phosg::JSON::list({0}), false);
  expect_eq(root.at("float0") >= phosg::JSON::list({0}), false);
  expect_eq(root.at("float0") == phosg::JSON::dict({{"zero", 0}}), false);
  expect_eq(root.at("float0") != phosg::JSON::dict({{"zero", 0}}), true);

  phosg::log_info_f("-- comparison shortcut operators (list vs. x)");
  expect_eq(root.at("list1") == nullptr, false);
  expect_eq(root.at("list1") != nullptr, true);
  expect_eq(root.at("list1") == true, false);
  expect_eq(root.at("list1") == false, false);
  expect_eq(root.at("list1") != true, true);
  expect_eq(root.at("list1") != false, true);
  expect_eq(root.at("list1") == "v", false);
  expect_eq(root.at("list1") != "v", true);
  expect_eq(root.at("list1") < "v", false);
  expect_eq(root.at("list1") <= "v", false);
  expect_eq(root.at("list1") > "v", false);
  expect_eq(root.at("list1") >= "v", false);
  expect_eq(root.at("list1") == std::string("nullptr"), false);
  expect_eq(root.at("list1") != std::string("nullptr"), true);
  expect_eq(root.at("list1") < std::string("nullptr"), false);
  expect_eq(root.at("list1") <= std::string("nullptr"), false);
  expect_eq(root.at("list1") > std::string("nullptr"), false);
  expect_eq(root.at("list1") >= std::string("nullptr"), false);
  expect_eq(root.at("list1") == 0, false);
  expect_eq(root.at("list1") != 0, true);
  expect_eq(root.at("list1") < 0, false);
  expect_eq(root.at("list1") <= 0, false);
  expect_eq(root.at("list1") > 0, false);
  expect_eq(root.at("list1") >= 0, false);
  expect_eq(root.at("list1") == 0.0, false);
  expect_eq(root.at("list1") != 0.0, true);
  expect_eq(root.at("list1") < 0.0, false);
  expect_eq(root.at("list1") <= 0.0, false);
  expect_eq(root.at("list1") > 0.0, false);
  expect_eq(root.at("list1") >= 0.0, false);
  expect_eq(root.at("list1") == phosg::JSON::list({0}), false);
  expect_eq(root.at("list1") == phosg::JSON::list({1}), true);
  expect_eq(root.at("list1") == phosg::JSON::list({2}), false);
  expect_eq(root.at("list1") == phosg::JSON::list({"string"}), false);
  expect_eq(root.at("list1") != phosg::JSON::list({0}), true);
  expect_eq(root.at("list1") != phosg::JSON::list({1}), false);
  expect_eq(root.at("list1") != phosg::JSON::list({2}), true);
  expect_eq(root.at("list1") != phosg::JSON::list({"string"}), true);
  expect_eq(root.at("list1") < phosg::JSON::list({0}), false);
  expect_eq(root.at("list1") < phosg::JSON::list({1}), false);
  expect_eq(root.at("list1") < phosg::JSON::list({2}), true);
  expect_eq(root.at("list1") < phosg::JSON::list({"string"}), false);
  expect_eq(root.at("list1") <= phosg::JSON::list({0}), false);
  expect_eq(root.at("list1") <= phosg::JSON::list({1}), true);
  expect_eq(root.at("list1") <= phosg::JSON::list({2}), true);
  expect_eq(root.at("list1") <= phosg::JSON::list({"string"}), false);
  expect_eq(root.at("list1") > phosg::JSON::list({0}), true);
  expect_eq(root.at("list1") > phosg::JSON::list({1}), false);
  expect_eq(root.at("list1") > phosg::JSON::list({2}), false);
  expect_eq(root.at("list1") > phosg::JSON::list({"string"}), false);
  expect_eq(root.at("list1") >= phosg::JSON::list({0}), true);
  expect_eq(root.at("list1") >= phosg::JSON::list({1}), true);
  expect_eq(root.at("list1") >= phosg::JSON::list({2}), false);
  expect_eq(root.at("list1") >= phosg::JSON::list({"string"}), false);
  expect_eq(root.at("list1") == phosg::JSON::dict({{"zero", 0}}), false);
  expect_eq(root.at("list1") != phosg::JSON::dict({{"zero", 0}}), true);

  phosg::log_info_f("-- comparison shortcut operators (dict vs. x)");
  expect_eq(root.at("dict1") == nullptr, false);
  expect_eq(root.at("dict1") != nullptr, true);
  expect_eq(root.at("dict1") == true, false);
  expect_eq(root.at("dict1") == false, false);
  expect_eq(root.at("dict1") != true, true);
  expect_eq(root.at("dict1") != false, true);
  expect_eq(root.at("dict1") == "v", false);
  expect_eq(root.at("dict1") != "v", true);
  expect_eq(root.at("dict1") < "v", false);
  expect_eq(root.at("dict1") <= "v", false);
  expect_eq(root.at("dict1") > "v", false);
  expect_eq(root.at("dict1") >= "v", false);
  expect_eq(root.at("dict1") == std::string("nullptr"), false);
  expect_eq(root.at("dict1") != std::string("nullptr"), true);
  expect_eq(root.at("dict1") < std::string("nullptr"), false);
  expect_eq(root.at("dict1") <= std::string("nullptr"), false);
  expect_eq(root.at("dict1") > std::string("nullptr"), false);
  expect_eq(root.at("dict1") >= std::string("nullptr"), false);
  expect_eq(root.at("dict1") == 0, false);
  expect_eq(root.at("dict1") != 0, true);
  expect_eq(root.at("dict1") < 0, false);
  expect_eq(root.at("dict1") <= 0, false);
  expect_eq(root.at("dict1") > 0, false);
  expect_eq(root.at("dict1") >= 0, false);
  expect_eq(root.at("dict1") == 0.0, false);
  expect_eq(root.at("dict1") != 0.0, true);
  expect_eq(root.at("dict1") < 0.0, false);
  expect_eq(root.at("dict1") <= 0.0, false);
  expect_eq(root.at("dict1") > 0.0, false);
  expect_eq(root.at("dict1") >= 0.0, false);
  expect_eq(root.at("dict1") == phosg::JSON::list({1}), false);
  expect_eq(root.at("dict1") != phosg::JSON::list({1}), true);
  expect_eq(root.at("dict1") < phosg::JSON::list({1}), false);
  expect_eq(root.at("dict1") <= phosg::JSON::list({1}), false);
  expect_eq(root.at("dict1") > phosg::JSON::list({1}), false);
  expect_eq(root.at("dict1") >= phosg::JSON::list({1}), false);
  expect_eq(root.at("dict1") == phosg::JSON::dict(), false);
  expect_eq(root.at("dict1") == phosg::JSON::dict({{"zero", 0}}), false);
  expect_eq(root.at("dict1") == phosg::JSON::dict({{"one", 1}}), true);
  expect_eq(root.at("dict1") == phosg::JSON::dict({{"one", 2}}), false);
  expect_eq(root.at("dict1") != phosg::JSON::dict(), true);
  expect_eq(root.at("dict1") != phosg::JSON::dict({{"zero", 0}}), true);
  expect_eq(root.at("dict1") != phosg::JSON::dict({{"one", 1}}), false);
  expect_eq(root.at("dict1") != phosg::JSON::dict({{"one", 2}}), true);

  phosg::log_info_f("-- get()");
  expect_eq(root.get("true", false), true);
  expect_eq(root.get("false", true), false);
  expect_eq(root.get("missing", false), false);
  expect_eq(root.get("string1", "def"), "v");
  expect_eq(root.get("missing", "def"), "def");
  expect_eq(root.get("int1", 290), 134);
  expect_eq(root.get("missing", 290), 290);
  expect_eq(root.get("float1", 3.0), 1.5);
  expect_eq(root.get("missing", 3.0), 3.0);
  expect_eq(root.get("list1", phosg::JSON::list({2})), phosg::JSON::list({1}));
  expect_eq(root.get("missing", phosg::JSON::list({2})), phosg::JSON::list({2}));
  expect_eq(root.get("dict1", phosg::JSON::dict({{"two", 2}})), phosg::JSON::dict({{"one", 1}}));
  expect_eq(root.get("missing", phosg::JSON::dict({{"two", 2}})), phosg::JSON::dict({{"two", 2}}));

  phosg::log_info_f("-- retrieval + equality (with other JSON objects)");
  expect_eq(root.at("null"), phosg::JSON(nullptr));
  expect_eq(root.at("true"), phosg::JSON(true));
  expect_eq(root.at("false"), phosg::JSON(false));
  expect_eq(root.at("string0"), phosg::JSON(""));
  expect_eq(root.at("string1"), phosg::JSON("v"));
  expect_eq(root.at("string2"), phosg::JSON("no special chars"));
  expect_eq(root.at("string3"), phosg::JSON("omg \"\'\\\t\n"));
  expect_eq(root.at("int0"), phosg::JSON((int64_t)0));
  expect_eq(root.at("int1"), phosg::JSON((int64_t)134));
  expect_eq(root.at("int2"), phosg::JSON((int64_t)-3214));
  expect_eq(root.at("float0"), phosg::JSON(0.0));
  expect_eq(root.at("float1"), phosg::JSON(1.5));
  expect_eq(root.at("float2"), phosg::JSON(-10.5));
  expect_eq(root.at("list0"), phosg::JSON::list());
  expect_eq(root.at("list1"), phosg::JSON::list({1}));
  expect_eq(root.at("list1").at(0), 1);
  expect_eq(root.at("dict0"), phosg::JSON::dict());
  expect_eq(root.at("dict1"), phosg::JSON::dict({{"one", 1}}));
  expect_eq(root.at("dict1").at("one"), phosg::JSON((int64_t)1));

  phosg::log_info_f("-- retrieval + unwrap + equality");
  expect_eq(root.at("true").as_bool(), true);
  expect_eq(root.at("false").as_bool(), false);
  expect_eq(root.at("string0").as_string(), "");
  expect_eq(root.at("string1").as_string(), "v");
  expect_eq(root.at("string2").as_string(), "no special chars");
  expect_eq(root.at("string3").as_string(), "omg \"\'\\\t\n");
  expect_eq(root.at("int0").as_int(), 0);
  expect_eq(root.at("int1").as_int(), 134);
  expect_eq(root.at("int2").as_int(), -3214);
  expect_eq(root.at("float0").as_float(), 0.0);
  expect_eq(root.at("float1").as_float(), 1.5);
  expect_eq(root.at("float2").as_float(), -10.5);
  expect_eq(root.at("list0").as_list(), std::vector<std::unique_ptr<phosg::JSON>>());
  expect_eq(root.at("list1").as_list().size(), 1);
  expect_eq(root.at("list1").at(0).as_int(), 1);
  expect_eq(root.at("dict0").as_dict().size(), 0);
  expect_eq(root.at("dict1").at("one").as_int(), 1);
  expect_eq(root.at("dict1").as_dict().size(), 1);

  phosg::log_info_f("-- serialize");
  expect_eq(root.at("null").serialize(), "null");
  expect_eq(root.at("true").serialize(), "true");
  expect_eq(root.at("false").serialize(), "false");
  expect_eq(root.at("null").serialize(one_char_trivial_option), "n");
  expect_eq(root.at("true").serialize(one_char_trivial_option), "t");
  expect_eq(root.at("false").serialize(one_char_trivial_option), "f");
  expect_eq(root.at("string0").serialize(), "\"\"");
  expect_eq(root.at("string1").serialize(), "\"v\"");
  expect_eq(root.at("string2").serialize(), "\"no special chars\"");
  expect_eq(root.at("string3").serialize(), "\"omg \\\"\'\\\\\\t\\n\"");
  expect_eq(root.at("int0").serialize(), "0");
  expect_eq(root.at("int1").serialize(), "134");
  expect_eq(root.at("int2").serialize(), "-3214");
  expect_eq(root.at("int0").serialize(hex_option), "0x0");
  expect_eq(root.at("int1").serialize(hex_option), "0x86");
  expect_eq(root.at("int2").serialize(hex_option), "-0xC8E");
  expect_eq(root.at("float0").serialize(), "0.0");
  expect_eq(root.at("float1").serialize(), "1.5");
  expect_eq(root.at("float2").serialize(), "-10.5");
  expect_eq(root.at("list0").serialize(), "[]");
  expect_eq(root.at("list1").serialize(), "[1]");
  expect_eq(root.at("dict0").serialize(), "{}");
  expect_eq(root.at("dict1").serialize(), "{\"one\":1}");

  phosg::log_info_f("-- serialize (format)");
  expect_eq(root.at("null").serialize(format_option), "null");
  expect_eq(root.at("true").serialize(format_option), "true");
  expect_eq(root.at("false").serialize(format_option), "false");
  expect_eq(root.at("null").serialize(format_option | one_char_trivial_option), "n");
  expect_eq(root.at("true").serialize(format_option | one_char_trivial_option), "t");
  expect_eq(root.at("false").serialize(format_option | one_char_trivial_option), "f");
  expect_eq(root.at("string0").serialize(format_option), "\"\"");
  expect_eq(root.at("string1").serialize(format_option), "\"v\"");
  expect_eq(root.at("string2").serialize(format_option), "\"no special chars\"");
  expect_eq(root.at("string3").serialize(format_option), "\"omg \\\"\'\\\\\\t\\n\"");
  expect_eq(root.at("int0").serialize(format_option), "0");
  expect_eq(root.at("int1").serialize(format_option), "134");
  expect_eq(root.at("int2").serialize(format_option), "-3214");
  expect_eq(root.at("int0").serialize(format_option | hex_option), "0x0");
  expect_eq(root.at("int1").serialize(format_option | hex_option), "0x86");
  expect_eq(root.at("int2").serialize(format_option | hex_option), "-0xC8E");
  expect_eq(root.at("float0").serialize(format_option), "0.0");
  expect_eq(root.at("float1").serialize(format_option), "1.5");
  expect_eq(root.at("float2").serialize(format_option), "-10.5");
  expect_eq(root.at("list0").serialize(format_option), "[]");
  expect_eq(root.at("list0").serialize(format_option | expand_option), "[]");
  expect_eq(root.at("list1").serialize(format_option), "[1]");
  expect_eq(root.at("list1").serialize(format_option | expand_option), "[\n  1\n]");
  expect_eq(root.at("dict0").serialize(format_option), "{}");
  expect_eq(root.at("dict0").serialize(format_option | expand_option), "{}");
  expect_eq(root.at("dict1").serialize(format_option), "{\"one\": 1}");
  expect_eq(root.at("dict1").serialize(format_option | expand_option), "{\n  \"one\": 1\n}");

  phosg::log_info_f("-- parse");
  expect_eq(root.at("null"), phosg::JSON::parse("null"));
  expect_eq(root.at("true"), phosg::JSON::parse("true"));
  expect_eq(root.at("false"), phosg::JSON::parse("false"));
  expect_eq(root.at("null"), phosg::JSON::parse("n"));
  expect_eq(root.at("true"), phosg::JSON::parse("t"));
  expect_eq(root.at("false"), phosg::JSON::parse("f"));
  expect_eq(root.at("string0"), phosg::JSON::parse("\"\""));
  expect_eq(root.at("string1"), phosg::JSON::parse("\"v\""));
  expect_eq(root.at("string2"), phosg::JSON::parse("\"no special chars\""));
  expect_eq(root.at("string3"), phosg::JSON::parse("\"omg \\\"\'\\\\\\t\\n\""));
  expect_eq(root.at("int0"), phosg::JSON::parse("0"));
  expect_eq(root.at("int1"), phosg::JSON::parse("134"));
  expect_eq(root.at("int2"), phosg::JSON::parse("-3214"));
  expect_eq(root.at("int0"), phosg::JSON::parse("0x0"));
  expect_eq(root.at("int1"), phosg::JSON::parse("0x86"));
  expect_eq(root.at("int2"), phosg::JSON::parse("-0xC8E"));
  expect_eq(root.at("float0"), phosg::JSON::parse("0.0"));
  expect_eq(root.at("float1"), phosg::JSON::parse("1.5"));
  expect_eq(root.at("float2"), phosg::JSON::parse("-10.5"));
  expect_eq(root.at("list0"), phosg::JSON::parse("[]"));
  expect_eq(root.at("list1"), phosg::JSON::parse("[1]"));
  expect_eq(root.at("dict0"), phosg::JSON::parse("{}"));
  expect_eq(root.at("dict1"), phosg::JSON::parse("{\"one\":1}"));

  phosg::log_info_f("-- parse list with trailing comma");
  expect_eq(root.at("list1"), phosg::JSON::parse("[1,]"));
  phosg::log_info_f("-- parse dict with trailing comma");
  expect_eq(root.at("dict1"), phosg::JSON::parse("{\"one\":1,}"));

  phosg::log_info_f("-- serialize / parse");
  expect_eq(phosg::JSON::parse(root.serialize()), root);
  phosg::log_info_f("-- serialize (format) / parse");
  expect_eq(phosg::JSON::parse(root.serialize(phosg::JSON::SerializeOption::FORMAT)), root);

  phosg::log_info_f("-- exceptions");
  expect_raises(std::out_of_range, [&]() {
    root.at("missing_key");
  });
  expect_raises(std::out_of_range, [&]() {
    root.at("list1").at(2);
  });
  expect_raises(phosg::JSON::type_error, [&]() {
    root.at("list1").as_dict();
  });
  expect_raises(phosg::JSON::parse_error, [&]() {
    phosg::JSON::parse("{this isn\'t valid json}");
  });
  expect_raises(phosg::JSON::parse_error, [&]() {
    phosg::JSON::parse("{} some garbage after valid JSON");
  });
  expect_raises(phosg::JSON::parse_error, [&]() {
    phosg::JSON::parse("{} \"valid phosg::JSON after some other valid JSON\"");
  });

  expect_eq(phosg::JSON::parse("false // a comment after valid JSON").serialize(), "false");
  expect_eq(phosg::JSON::parse("false     ").serialize(), "false");

  phosg::log_info_f("-- comments");
  expect_eq(phosg::JSON::parse("// this is null\nnull"), nullptr);
  expect_eq(phosg::JSON::parse("[\n// empty list\n]"), phosg::JSON::list());
  expect_eq(phosg::JSON::parse("{\n// empty dict\n}"), phosg::JSON::dict());

  phosg::log_info_f("-- extensions in strict mode");
  expect_raises(phosg::JSON::parse_error, [&]() {
    phosg::JSON::parse("0x123", 5, true);
  });
  expect_raises(phosg::JSON::parse_error, [&]() {
    phosg::JSON::parse("// this is null\nnull", 20, true);
  });

  struct TestThing {
    uint64_t value;
    TestThing(uint64_t v) : value(v) {}
    TestThing(const phosg::JSON& json, double div = 1.0) : value(json.as_int() / div) {}
    bool operator<(const TestThing& other) const {
      return (this->value < other.value);
    }
    bool operator==(const TestThing& other) const {
      return (this->value == other.value);
    }
    phosg::JSON json(double mult = 1.0) const {
      return static_cast<double>(this->value) * mult;
    }
  };
  struct TestThingStr {
    uint64_t value;
    TestThingStr(uint64_t v) : value(v) {}
    TestThingStr(const phosg::JSON& json, double div = 1.0) : value(json.as_int() / div) {}
    bool operator<(const TestThingStr& other) const {
      return (this->value < other.value);
    }
    bool operator==(const TestThingStr& other) const {
      return (this->value == other.value);
    }
    std::string str(size_t places = 1) const {
      return std::format("value:{:0{}}", this->value, places);
    }
  };

  phosg::log_info_f("-- implicit conversion in list constructor (bool)");
  {
    std::vector<bool> values{false, true, false, true, true};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[false,true,false,true,true]");
    expect_eq(values, json.as<std::vector<bool>>());
  }
  phosg::log_info_f("-- implicit conversion in list constructor (uint64_t)");
  {
    std::vector<uint64_t> values{0, 1, 0x8000};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[0,1,32768]");
    expect_eq(values, json.as<std::vector<uint64_t>>());
  }
  phosg::log_info_f("-- implicit conversion in list constructor (set<uint64_t>)");
  {
    std::set<uint64_t> values{0, 1, 0x8000};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[0,1,32768]");
    expect_eq(values, json.as<std::set<uint64_t>>());
  }
  phosg::log_info_f("-- implicit conversion in list constructor (array<uint64_t>)");
  {
    std::array<uint64_t, 3> values{0, 1, 0x8000};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[0,1,32768]");
    expect_eq(values, (json.as<std::array<uint64_t, 3>>()));
  }
  phosg::log_info_f("-- implicit conversion in list constructor (unique_ptr<uint64_t>)");
  {
    std::array<std::unique_ptr<uint64_t>, 3> values{std::make_unique<uint64_t>(0), std::make_unique<uint64_t>(1), std::make_unique<uint64_t>(0x8000)};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[0,1,32768]");
    auto decoded = json.as<std::array<std::unique_ptr<uint64_t>, 3>>();
    expect_eq(*decoded[0], 0);
    expect_eq(*decoded[1], 1);
    expect_eq(*decoded[2], 0x8000);
  }
  phosg::log_info_f("-- implicit conversion in list constructor (shared_ptr<uint64_t>)");
  {
    std::vector<std::shared_ptr<uint64_t>> values{std::make_shared<uint64_t>(0), std::make_shared<uint64_t>(1), std::make_shared<uint64_t>(0x8000)};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[0,1,32768]");
    auto decoded = json.as<std::vector<std::shared_ptr<uint64_t>>>();
    expect_eq(decoded.size(), 3);
    expect_eq(*decoded[0], 0);
    expect_eq(*decoded[1], 1);
    expect_eq(*decoded[2], 0x8000);
  }
  phosg::log_info_f("-- implicit conversion in list constructor (float)");
  {
    std::vector<float> values{0.0, -1.0, 0.5};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[0.0,-1.0,0.5]");
    expect_eq(values, json.as<std::vector<float>>());
  }
  phosg::log_info_f("-- implicit conversion in list constructor (string)");
  {
    std::vector<std::string> values{"", "0123456789", "abcdefghijklmnopqrstuvwxyz"};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[\"\",\"0123456789\",\"abcdefghijklmnopqrstuvwxyz\"]");
    expect_eq(values, json.as<std::vector<std::string>>());
  }
  phosg::log_info_f("-- implicit conversion in list constructor (json())");
  {
    std::vector<TestThing> values{{0}, {1}, {32000}};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[0.0,1.0,32000.0]");
    expect_eq(values, json.as<std::vector<TestThing>>());
  }
  phosg::log_info_f("-- implicit conversion in list constructor (json(...))");
  {
    std::vector<TestThing> values{{0}, {1}, {32000}};
    phosg::JSON json{values, 2};
    expect_eq(json.serialize(), "[0.0,2.0,64000.0]");
    expect_eq(values, json.as<std::vector<TestThing>>(2.0));
  }

  // Have to sort dict keys here since we check against the serialized representation
  uint32_t flags = phosg::JSON::SerializeOption::SORT_DICT_KEYS;
  phosg::log_info_f("-- implicit conversion in dict constructor (string, bool)");
  {
    std::unordered_map<std::string, bool> values{{"nope", false}, {"yep", true}, {"negative", false}, {"positive", true}};
    phosg::JSON json{values};
    expect_eq(json.serialize(flags), "{\"negative\":false,\"nope\":false,\"positive\":true,\"yep\":true}");
    expect_eq(values, (json.as<std::unordered_map<std::string, bool>>()));
  }
  phosg::log_info_f("-- implicit conversion in dict constructor (string, uint64_t)");
  {
    std::map<std::string, uint64_t> values{{"zero", 0}, {"one", 1}, {"big", 0x8000}};
    phosg::JSON json{values};
    expect_eq(json.serialize(flags), "{\"big\":32768,\"one\":1,\"zero\":0}");
    expect_eq(values, (json.as<std::map<std::string, uint64_t>>()));
  }
  phosg::log_info_f("-- implicit conversion in dict constructor (size_t, uint64_t)");
  {
    std::map<size_t, uint64_t> values{{0, 0}, {1, 1}, {0x8000, 0x8000}};
    phosg::JSON json{values};
    expect_eq(json.serialize(flags), "{\"0\":0,\"1\":1,\"32768\":32768}");
    expect_eq(values, (json.as<std::map<size_t, uint64_t>>()));
  }
  phosg::log_info_f("-- implicit conversion in dict constructor (size_t, shared_ptr<uint64_t>)");
  {
    std::map<size_t, std::shared_ptr<uint64_t>> values{{0, std::make_shared<uint64_t>(0)}, {1, std::make_shared<uint64_t>(1)}, {0x8000, std::make_shared<uint64_t>(0x8000)}};
    phosg::JSON json{values};
    expect_eq(json.serialize(flags), "{\"0\":0,\"1\":1,\"32768\":32768}");
    auto decoded = json.as<std::map<size_t, std::shared_ptr<uint64_t>>>();
    expect_eq(decoded.size(), 3);
    expect_eq(*decoded.at(0), 0);
    expect_eq(*decoded.at(1), 1);
    expect_eq(*decoded.at(0x8000), 0x8000);
  }
  phosg::log_info_f("-- implicit conversion in dict constructor (string, float)");
  {
    std::unordered_map<std::string, float> values{{"zero", 0.0}, {"neg_one", -1.0}, {"half", 0.5}};
    phosg::JSON json{values};
    expect_eq(json.serialize(flags), "{\"half\":0.5,\"neg_one\":-1.0,\"zero\":0.0}");
    expect_eq(values, (json.as<std::unordered_map<std::string, float>>()));
  }
  phosg::log_info_f("-- implicit conversion in dict constructor (string, string)");
  {
    std::map<std::string, std::string> values{{"empty", ""}, {"nums", "0123456789"}, {"alpha", "abcdefghijklmnopqrstuvwxyz"}};
    phosg::JSON json{values};
    expect_eq(json.serialize(flags), "{\"alpha\":\"abcdefghijklmnopqrstuvwxyz\",\"empty\":\"\",\"nums\":\"0123456789\"}");
    expect_eq(values, (json.as<std::map<std::string, std::string>>()));
  }
  phosg::log_info_f("-- implicit conversion in dict constructor (str(), json())");
  {
    std::map<TestThingStr, TestThing> values{{{0}, {0}}, {{1}, {1}}, {{32000}, {32000}}};
    expect_eq(phosg::JSON{values}.serialize(flags), "{\"value:0\":0.0,\"value:1\":1.0,\"value:32000\":32000.0}");
  }
  phosg::log_info_f("-- implicit conversion in dict constructor (str(), json(...))");
  {
    std::map<TestThingStr, TestThing> values{{{0}, {0}}, {{1}, {1}}, {{32000}, {32000}}};
    expect_eq((phosg::JSON{values, 2}.serialize(flags)), "{\"value:0\":0.0,\"value:1\":2.0,\"value:32000\":64000.0}");
  }

  phosg::log_info_f("-- pair/tuple packing");
  {
    std::pair<int, std::string> p = std::make_pair(3, "three");
    std::tuple<int, std::string, bool> t = std::make_tuple(4, "four", true);
    phosg::JSON p_json(p);
    phosg::JSON t_json(t);
    expect_eq(p_json.serialize(), "[3,\"three\"]");
    expect_eq(t_json.serialize(), "[4,\"four\",true]");
  }

  phosg::log_info_f("-- pair unpacking");
  {
    auto list = phosg::JSON::list({3, "str"});
    auto [int_v, str_v] = list.as<std::pair<int, std::string>>();
    expect_eq(int_v, 3);
    expect_eq(str_v, "str");
  }
  phosg::log_info_f("-- tuple unpacking");
  {
    auto list = phosg::JSON::list({3, false, "str", 4.0});
    auto [int_v, bool_v, str_v, float_v] = list.as<std::tuple<int, bool, std::string, float>>();
    expect_eq(int_v, 3);
    expect_eq(bool_v, false);
    expect_eq(str_v, "str");
    expect_eq(float_v, 4.0);
  }
  phosg::log_info_f("-- tuple unpacking with partial parsing");
  {
    auto list = phosg::JSON::list({3, false, "str", 4.0, nullptr});
    auto [int_v, bool_v, str_v, float_v, null_json] = list.as<std::tuple<int, bool, std::string, float, const phosg::JSON&>>();
    expect_eq(int_v, 3);
    expect_eq(bool_v, false);
    expect_eq(str_v, "str");
    expect_eq(float_v, 4.0);
    expect_eq(null_json.is_null(), true);
  }

  phosg::log_info_f("-- enum values");
  {
    std::vector<JSONTestEnum> values{JSONTestEnum::ONE, JSONTestEnum::THREE, JSONTestEnum::TWO};
    phosg::JSON json{values};
    expect_eq(json.serialize(), "[\"ONE\",\"THREE\",\"TWO\"]");
    expect_eq(json.as<std::vector<JSONTestEnum>>(), values);
  }
  phosg::log_info_f("-- enum keys");
  {
    std::unordered_map<JSONTestEnum, std::string> values{{JSONTestEnum::ONE, "one"}, {JSONTestEnum::THREE, "three"}, {JSONTestEnum::TWO, "two"}};
    phosg::JSON json{values};
    expect_eq(json.serialize(flags), "{\"ONE\":\"one\",\"THREE\":\"three\",\"TWO\":\"two\"}");
    expect_eq((json.as<std::unordered_map<JSONTestEnum, std::string>>()), values);
  }

  phosg::log_info_f("JSONTest: all tests passed");
  return 0;
}
