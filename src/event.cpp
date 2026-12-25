#include "prism_mw/event.hpp"

#include <atomic>
#include <cstring>

namespace prism_mw {

namespace {

constexpr std::uint32_t kWireMagic = 0x5052534DU;  // "PRSM"

enum class WireParamTag : std::uint8_t {
  Int64 = 1,
  Double = 2,
  Bool = 3,
  String = 4,
  Bytes = 5,
};

template <typename T>
void append_pod(std::vector<std::byte>& out, const T& val) {
  static_assert(std::is_trivially_copyable_v<T>);
  const auto offset = out.size();
  out.resize(offset + sizeof(T));
  std::memcpy(out.data() + offset, &val, sizeof(T));
}

void append_string(std::vector<std::byte>& out, std::string_view s) {
  const auto len = static_cast<std::uint32_t>(s.size());
  append_pod(out, len);
  const auto offset = out.size();
  out.resize(offset + s.size());
  if (!s.empty()) {
    std::memcpy(out.data() + offset, s.data(), s.size());
  }
}

template <typename T>
bool read_pod(std::span<const std::byte>& cursor, T& out) noexcept {
  static_assert(std::is_trivially_copyable_v<T>);
  if (cursor.size() < sizeof(T)) {
    return false;
  }
  std::memcpy(&out, cursor.data(), sizeof(T));
  cursor = cursor.subspan(sizeof(T));
  return true;
}

bool read_string(std::span<const std::byte>& cursor, std::string& out) {
  std::uint32_t len = 0;
  if (!read_pod(cursor, len) || cursor.size() < len) {
    return false;
  }
  out.assign(reinterpret_cast<const char*>(cursor.data()), len);
  cursor = cursor.subspan(len);
  return true;
}

}  // namespace

std::uint64_t Event::next_id() noexcept {
  static std::atomic<std::uint64_t> counter{1};
  return counter.fetch_add(1, std::memory_order_relaxed);
}

Event::Event(std::string name, EventType type)
    : id_(next_id()), name_(std::move(name)), type_(type) {}

std::shared_ptr<Event> Event::clone() const {
  return std::make_shared<Event>(*this);
}

bool Event::has_parameter(std::string_view key) const noexcept {
  return params_.find(key) != params_.end();
}

bool Event::remove_parameter(std::string_view key) noexcept {
  const auto it = params_.find(key);
  if (it == params_.end()) {
    return false;
  }
  params_.erase(it);
  return true;
}

std::vector<std::byte> Event::serialize() const {
  std::vector<std::byte> buffer;
  buffer.reserve(128);

  append_pod(buffer, kWireMagic);
  append_pod(buffer, id_);
  const std::uint8_t has_corr = correlation_id_.has_value() ? 1U : 0U;
  append_pod(buffer, has_corr);
  if (correlation_id_.has_value()) {
    append_pod(buffer, *correlation_id_);
  }
  append_pod(buffer, static_cast<std::uint8_t>(type_));
  append_string(buffer, name_);

  std::uint32_t serializable_count = 0;
  for (const auto& [key, val] : params_) {
    if (val.type() == typeid(std::int64_t) || val.type() == typeid(double) ||
        val.type() == typeid(bool) || val.type() == typeid(std::string) ||
        val.type() == typeid(std::vector<std::byte>)) {
      ++serializable_count;
    }
  }

  append_pod(buffer, serializable_count);
  for (const auto& [key, val] : params_) {
    if (const auto* i64 = std::any_cast<std::int64_t>(&val)) {
      append_pod(buffer, static_cast<std::uint8_t>(WireParamTag::Int64));
      append_string(buffer, key);
      append_pod(buffer, *i64);
    } else if (const auto* dbl = std::any_cast<double>(&val)) {
      append_pod(buffer, static_cast<std::uint8_t>(WireParamTag::Double));
      append_string(buffer, key);
      append_pod(buffer, *dbl);
    } else if (const auto* b = std::any_cast<bool>(&val)) {
      append_pod(buffer, static_cast<std::uint8_t>(WireParamTag::Bool));
      append_string(buffer, key);
      const std::uint8_t byte_val = *b ? 1U : 0U;
      append_pod(buffer, byte_val);
    } else if (const auto* str = std::any_cast<std::string>(&val)) {
      append_pod(buffer, static_cast<std::uint8_t>(WireParamTag::String));
      append_string(buffer, key);
      append_string(buffer, *str);
    } else if (const auto* bytes = std::any_cast<std::vector<std::byte>>(&val)) {
      append_pod(buffer, static_cast<std::uint8_t>(WireParamTag::Bytes));
      append_string(buffer, key);
      const auto len = static_cast<std::uint32_t>(bytes->size());
      append_pod(buffer, len);
      const auto offset = buffer.size();
      buffer.resize(offset + bytes->size());
      if (!bytes->empty()) {
        std::memcpy(buffer.data() + offset, bytes->data(), bytes->size());
      }
    }
  }

  return buffer;
}

std::optional<Event> Event::deserialize(std::span<const std::byte> data) {
  auto cursor = data;
  std::uint32_t magic = 0;
  if (!read_pod(cursor, magic) || magic != kWireMagic) {
    return std::nullopt;
  }

  std::uint64_t id = 0;
  std::uint8_t has_corr = 0;
  if (!read_pod(cursor, id) || !read_pod(cursor, has_corr)) {
    return std::nullopt;
  }

  std::optional<std::uint64_t> corr_id;
  if (has_corr != 0) {
    std::uint64_t cid = 0;
    if (!read_pod(cursor, cid)) {
      return std::nullopt;
    }
    corr_id = cid;
  }

  std::uint8_t raw_type = 0;
  std::string name;
  if (!read_pod(cursor, raw_type) || raw_type > static_cast<std::uint8_t>(EventType::Peer) ||
      !read_string(cursor, name)) {
    return std::nullopt;
  }

  Event evt(std::move(name), static_cast<EventType>(raw_type));
  evt.set_id(id);
  if (corr_id.has_value()) {
    evt.set_correlation_id(*corr_id);
  }

  std::uint32_t param_count = 0;
  if (!read_pod(cursor, param_count)) {
    return std::nullopt;
  }

  for (std::uint32_t i = 0; i < param_count; ++i) {
    std::uint8_t raw_tag = 0;
    std::string key;
    if (!read_pod(cursor, raw_tag) || !read_string(cursor, key)) {
      return std::nullopt;
    }

    switch (static_cast<WireParamTag>(raw_tag)) {
      case WireParamTag::Int64: {
        std::int64_t v = 0;
        if (!read_pod(cursor, v)) {
          return std::nullopt;
        }
        evt.set_parameter(std::move(key), v);
        break;
      }
      case WireParamTag::Double: {
        double v = 0.0;
        if (!read_pod(cursor, v)) {
          return std::nullopt;
        }
        evt.set_parameter(std::move(key), v);
        break;
      }
      case WireParamTag::Bool: {
        std::uint8_t v = 0;
        if (!read_pod(cursor, v)) {
          return std::nullopt;
        }
        evt.set_parameter(std::move(key), v != 0);
        break;
      }
      case WireParamTag::String: {
        std::string v;
        if (!read_string(cursor, v)) {
          return std::nullopt;
        }
        evt.set_parameter(std::move(key), std::move(v));
        break;
      }
      case WireParamTag::Bytes: {
        std::uint32_t len = 0;
        if (!read_pod(cursor, len) || cursor.size() < len) {
          return std::nullopt;
        }
        std::vector<std::byte> bytes(cursor.begin(), cursor.begin() + len);
        cursor = cursor.subspan(len);
        evt.set_parameter(std::move(key), std::move(bytes));
        break;
      }
      default:
        return std::nullopt;
    }
  }

  return evt;
}

ExtensibleEvent::ExtensibleEvent(std::string name, EventType type, DeliveryGuarantee guarantee)
    : Event(std::move(name), type), guarantee_(guarantee) {}

std::shared_ptr<Event> ExtensibleEvent::clone() const {
  return std::make_shared<ExtensibleEvent>(*this);
}

}  // namespace prism_mw
