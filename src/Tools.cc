#include "Tools.hh"

#include <iostream>

namespace phosg {

CallOnDestroy::CallOnDestroy(std::function<void()> f) : f(f) {}

CallOnDestroy::~CallOnDestroy() {
  this->f();
}

bool prompt_yes_no(std::string_view prompt) {
  while (true) {
    fwrite_fmt(stdout, "{} (y/n): ", prompt);
    auto response = fgets(stdin);
    if (response.empty()) { // EOF
      return false;
    }
    phosg::strip_whitespace(response);

    auto lower_response = tolower(response);
    if (lower_response == "y" || lower_response == "yes") {
      return true;
    }
    if (lower_response == "n" || lower_response == "no") {
      return false;
    }
    fwrite_fmt(stdout, "Invalid response; please enter 'y' or 'n': ", prompt);
  }
}

} // namespace phosg
