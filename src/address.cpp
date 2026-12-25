#include "prism-mw/address.hpp"

#include <array>
#include <charconv>

namespace prism_mw {

namespace {
constexpr std::size_t kOctetCount = 4;
constexpr std::int64_t kOctetBase = 256;
}  // namespace

std::optional<Address> Address::parse_dotted(std::string_view dotted) noexcept {
  std::int64_t result = 0;
  std::size_t start = 0;

  for (std::size_t i = 0; i < kOctetCount; ++i) {
    const auto dot_pos = dotted.find('.', start);
    if (i + 1 < kOctetCount && dot_pos == std::string_view::npos) {
      return std::nullopt;
    }
    if (i + 1 == kOctetCount && dot_pos != std::string_view::npos) {
      return std::nullopt;
    }

    const auto token = (dot_pos == std::string_view::npos)
                           ? dotted.substr(start)
                           : dotted.substr(start, dot_pos - start);
    if (token.empty()) {
      return std::nullopt;
    }

    int octet = -1;
    const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), octet);
    if (ec != std::errc{} || ptr != token.data() + token.size() || octet < 0 || octet >= 256) {
      return std::nullopt;
    }

    result = result * kOctetBase + static_cast<std::int64_t>(octet);
    if (dot_pos != std::string_view::npos) {
      start = dot_pos + 1;
    }
  }

  return Address{result};
}

std::string Address::to_dotted_string() const {
  if (id_ < 0) {
    return "invalid";
  }

  std::array<std::int64_t, kOctetCount> octets{};
  std::int64_t value = id_;
  for (std::size_t i = kOctetCount; i > 0; --i) {
    octets[i - 1] = value % kOctetBase;
    value /= kOctetBase;
  }

  return std::to_string(octets[0]) + "." + std::to_string(octets[1]) + "." +
         std::to_string(octets[2]) + "." + std::to_string(octets[3]);
}

}  // namespace prism_mw
