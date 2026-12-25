#include "prism_mw/brick.hpp"
#include "prism_mw/scaffold.hpp"

namespace prism_mw {

Brick::Brick(std::string name, BrickStyle style)
    : name_(std::move(name)), style_(style) {}

void Brick::set_scaffold(std::shared_ptr<Scaffold> scaffold) {
  scaffold_ = std::move(scaffold);
}

}  // namespace prism_mw
