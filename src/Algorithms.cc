#include "Algorithms.hh"

namespace phosg {

void enforce_print_diff_ordering(std::vector<EditAction>& edits) {
  ssize_t run_start_index = -1;
  size_t add_count = 0;
  size_t delete_count = 0;

  auto commit_run = [&]() -> void {
    for (size_t z = run_start_index; z < run_start_index + delete_count; z++) {
      edits[z] = EditAction::DELETE;
    }
    for (size_t z = run_start_index + delete_count; z < run_start_index + delete_count + add_count; z++) {
      edits[z] = EditAction::ADD;
    }
    run_start_index = -1;
  };

  for (size_t z = 0; z < edits.size(); z++) {
    switch (edits[z]) {
      case EditAction::EDIT:
        if (run_start_index >= 0) {
          commit_run();
        }
        break;
      case EditAction::ADD:
      case EditAction::DELETE:
        if (run_start_index < 0) {
          run_start_index = z;
          add_count = 0;
          delete_count = 0;
        }
        if (edits[z] == EditAction::ADD) {
          add_count++;
        } else {
          delete_count++;
        }
        break;
      default:
        throw std::logic_error("Unknown edit action");
    }
  }
  if (run_start_index >= 0) {
    commit_run();
  }
}

} // namespace phosg
