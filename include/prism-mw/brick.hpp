#ifndef PRISM_MW_BRICK_HPP_
#define PRISM_MW_BRICK_HPP_

#include "prism-mw/types.hpp"

#include <memory>
#include <string>

namespace prism_mw {

class Event;
class Scaffold;

class Brick {
public:
  explicit Brick(std::string name, BrickStyle style = BrickStyle::Default);
  virtual ~Brick() = default;

  Brick(const Brick&) = delete;
  Brick& operator=(const Brick&) = delete;

  virtual void start() {}
  virtual void stop() {}
  virtual void handle(const Event& event) = 0;

  [[nodiscard]] const std::string& name() const noexcept { return name_; }
  void set_name(std::string name) { name_ = std::move(name); }

  [[nodiscard]] BrickStyle style() const noexcept { return style_; }
  void set_style(BrickStyle style) noexcept { style_ = style; }

  [[nodiscard]] std::shared_ptr<Scaffold> scaffold() const noexcept { return scaffold_; }
  virtual void set_scaffold(std::shared_ptr<Scaffold> scaffold);

private:
  std::string name_;
  BrickStyle style_{BrickStyle::Default};
  std::shared_ptr<Scaffold> scaffold_;
};

}  // namespace prism_mw

#endif  // PRISM_MW_BRICK_HPP_
