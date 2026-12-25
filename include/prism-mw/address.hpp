#ifndef PRISM_MW_ADDRESS_HPP_
#define PRISM_MW_ADDRESS_HPP_

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace prism_mw {

class Address {
public:
  constexpr Address() noexcept = default;
  constexpr explicit Address(std::int64_t id) noexcept : id_(id) {}

  [[nodiscard]] static std::optional<Address> parse_dotted(std::string_view dotted) noexcept;

  [[nodiscard]] constexpr std::int64_t id() const noexcept { return id_; }
  [[nodiscard]] constexpr bool is_valid() const noexcept { return id_ >= 0; }

  [[nodiscard]] constexpr Address next() const noexcept { return Address{id_ + 1}; }
  [[nodiscard]] constexpr Address prev() const noexcept {
    return Address{id_ > 0 ? id_ - 1 : 0};
  }

  [[nodiscard]] std::string to_dotted_string() const;

  auto operator<=>(const Address&) const = default;

private:
  std::int64_t id_{-1};
};

}  // namespace prism_mw

#endif  // PRISM_MW_ADDRESS_HPP_
