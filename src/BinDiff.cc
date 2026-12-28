#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <filesystem>
#include <string>

#include "Arguments.hh"
#include "Filesystem.hh"
#include "JSON.hh"

void print_usage() {
  phosg::fwrite_fmt(stderr, "\
Usage: bindiff [options] file1 file2\n\
\n\
If either file1 or file2 is -, read from standard input. If both are -,\n\
bindiffexits immediately with no output.\n\
\n\
Options:\n\
  --help: You're reading it now.\n\
  --context=N: Show N lines of matching bytes around each differing byte.\n\
      (Default 3)\n\
  --color: Highlight differing bytes even if the output is not a TTY.\n\
  --no-color: Don't highlight differing bytes even if the output is a TTY.\n\
  --start-address=ADDR: Address the first byte as ADDR (hex) instead of 0.\n\
\n");
}

bool diff_items(
    std::string_view filename1,
    std::string_view filename2,
    size_t context_lines,
    size_t base_offset,
    bool use_text,
    bool use_color,
    bool is_root) {
  enum class FileType {
    FILE = 0,
    DIRECTORY,
    MISSING,
  };
  FileType type1 = std::filesystem::is_directory(filename1)
      ? FileType::DIRECTORY
      : std::filesystem::exists(filename1)
      ? FileType::FILE
      : FileType::MISSING;
  FileType type2 = std::filesystem::is_directory(filename2)
      ? FileType::DIRECTORY
      : std::filesystem::exists(filename2)
      ? FileType::FILE
      : FileType::MISSING;

  if (type1 == type2) {
    if (type1 == FileType::DIRECTORY) {
      auto dir1_items = phosg::list_directory(filename1);
      auto dir2_items = phosg::list_directory(filename2);
      auto all_items = dir1_items;
      all_items.insert(dir2_items.begin(), dir2_items.end());
      bool ret = true;
      for (const auto& item : all_items) {
        ret = diff_items(std::format("{}/{}", filename1, item), std::format("{}/{}", filename2, item), context_lines, base_offset, use_text, use_color, false) && ret;
      }
      phosg::fwrite_fmt(stdout, "... ({}) {} vs. {}\n", ret ? "same" : "different", filename1, filename2);
      return ret;

    } else if (type1 == FileType::FILE) {
      std::string data1 = (is_root && (filename1 == "-")) ? phosg::read_all(stdin) : phosg::load_file(filename1);
      std::string data2 = (is_root && (filename2 == "-")) ? phosg::read_all(stdin) : phosg::load_file(filename2);
      bool ret;
      if (use_text) {
        ret = phosg::print_text_diff(stdout, data1, data2, use_color, context_lines);
      } else {
        ret = phosg::print_binary_diff(
            stdout, data1.data(), data1.size(), data2.data(), data2.size(), use_color, context_lines, base_offset);
      }
      if (!is_root) {
        phosg::fwrite_fmt(stdout, "... ({}) {} vs. {}\n", ret ? "same" : "different", filename1, filename2);
      }
      return ret;

    } else if (type1 == FileType::MISSING) {
      phosg::fwrite_fmt(stdout, "... (same) Neither {} nor {} exists\n", filename1, filename2);
      return true;
    }

  } else if (type1 == FileType::MISSING) {
    phosg::fwrite_fmt(stdout, "... (different) {} does not exist, but {} exists\n", filename1, filename2);
    return false;

  } else if (type2 == FileType::MISSING) {
    phosg::fwrite_fmt(stdout, "... (different) {} exists, but {} does not exist\n", filename1, filename2);
    return false;

  } else if (type1 == FileType::DIRECTORY) {
    phosg::fwrite_fmt(stdout, "... (different) {} is a directory, but {} is not a directory\n", filename1, filename2);
    return false;

  } else if (type2 == FileType::DIRECTORY) {
    phosg::fwrite_fmt(stdout, "... (different) {} is not a directory, but {} is a directory\n", filename1, filename2);
    return false;
  }

  throw std::logic_error("Unhandled file type case");
}

int main(int argc, char** argv) {
  phosg::Arguments args(argv, argc);
  if (args.get<bool>("help")) {
    print_usage();
    return 0;
  }

  auto filename1 = args.get<std::string>(1);
  auto filename2 = args.get<std::string>(2);
  if (filename1 == filename2) {
    return 0;
  }

  bool use_color;
  if (args.get<bool>("no-color")) {
    use_color = false;
  } else if (args.get<bool>("color")) {
    use_color = true;
  } else {
    use_color = isatty(fileno(stdout));
  }

  bool use_text = args.get<bool>("text");
  size_t context_lines = args.get<size_t>("context", 3);
  uint64_t base_offset = args.get<uint64_t>("start-address", 0, phosg::Arguments::IntFormat::HEX);
  return diff_items(filename1, filename2, context_lines, base_offset, use_text, use_color, true) ? 0 : 1;
}
