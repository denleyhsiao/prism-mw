#ifndef PRISM_MW_EVENT_HPP_
#define PRISM_MW_EVENT_HPP_

#include "prism-mw/types.hpp"

#include <any>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace prism_mw {

class Brick;
class Port;

class Event : public ISerializable {
public:
  using Clock = std::chrono::steady_clock;
  using TimePoint = Clock::time_point;
  using ParameterMap = std::map<std::string, std::any, std::less<>>;

  explicit Event(std::string name, EventType type = EventType::Request);
  Event(const Event&) = default;
  Event(Event&&) noexcept = default;
  Event& operator=(const Event&) = default;
  Event& operator=(Event&&) noexcept = default;
  ~Event() override = default;

  [[nodiscard]] virtual std::shared_ptr<Event> clone() const;

  [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
  void set_id(std::uint64_t id) noexcept { id_ = id; }

  [[nodiscard]] std::optional<std::uint64_t> correlation_id() const noexcept {
    return correlation_id_;
  }
  void set_correlation_id(std::uint64_t id) noexcept { correlation_id_ = id; }

  [[nodiscard]] const std::string& name() const noexcept { return name_; }
  [[nodiscard]] EventType type() const noexcept { return type_; }
  void set_type(EventType type) noexcept { type_ = type; }

  template <typename T>
  void set_parameter(std::string key, T&& value) {
    params_.insert_or_assign(std::move(key), normalize_value(std::forward<T>(value)));
  }

  template <typename T>
  bool add_parameter(std::string key, T&& value) {
    if (has_parameter(key)) {
      return false;
    }
    params_.emplace(std::move(key), normalize_value(std::forward<T>(value)));
    return true;
  }

  [[nodiscard]] bool has_parameter(std::string_view key) const noexcept;
  bool remove_parameter(std::string_view key) noexcept;
  [[nodiscard]] std::size_t parameter_count() const noexcept { return params_.size(); }
  [[nodiscard]] const ParameterMap& parameters() const noexcept { return params_; }

  template <typename T>
  [[nodiscard]] std::optional<T> get_parameter(std::string_view key) const {
    const auto it = params_.find(key);
    if (it == params_.end()) {
      return std::nullopt;
    }
    if (const auto* exact = std::any_cast<T>(&it->second)) {
      return *exact;
    }
    if constexpr (std::integral<T> && !std::same_as<T, bool>) {
      if (const auto* i64 = std::any_cast<std::int64_t>(&it->second)) {
        return static_cast<T>(*i64);
      }
      if (const auto* i32 = std::any_cast<int>(&it->second)) {
        return static_cast<T>(*i32);
      }
    }
    if constexpr (std::floating_point<T>) {
      if (const auto* dbl = std::any_cast<double>(&it->second)) {
        return static_cast<T>(*dbl);
      }
      if (const auto* flt = std::any_cast<float>(&it->second)) {
        return static_cast<T>(*flt);
      }
    }
    return std::nullopt;
  }

  [[nodiscard]] Brick* originating_brick() const noexcept { return originating_brick_; }
  void set_originating_brick(Brick* brick) noexcept { originating_brick_ = brick; }

  [[nodiscard]] Brick* handling_brick() const noexcept { return handling_brick_; }
  void set_handling_brick(Brick* brick) noexcept { handling_brick_ = brick; }

  [[nodiscard]] Port* ingress_port() const noexcept { return ingress_port_; }
  void set_ingress_port(Port* port) noexcept { ingress_port_ = port; }

  [[nodiscard]] std::optional<TimePoint> deadline() const noexcept { return deadline_; }
  void set_deadline(TimePoint deadline) noexcept { deadline_ = deadline; }

  [[nodiscard]] std::vector<std::byte> serialize() const override;
  [[nodiscard]] static std::optional<Event> deserialize(std::span<const std::byte> data);

private:
  template <typename T>
  static std::any normalize_value(T&& value) {
    using Decayed = std::decay_t<T>;
    if constexpr (std::same_as<Decayed, const char*> || std::same_as<Decayed, char*> ||
                  std::same_as<Decayed, std::string_view>) {
      return std::any{std::string(value)};
    } else if constexpr (std::integral<Decayed> && !std::same_as<Decayed, bool>) {
      return std::any{static_cast<std::int64_t>(value)};
    } else if constexpr (std::floating_point<Decayed>) {
      return std::any{static_cast<double>(value)};
    } else {
      return std::any{std::forward<T>(value)};
    }
  }

  static std::uint64_t next_id() noexcept;

  std::uint64_t id_{0};
  std::optional<std::uint64_t> correlation_id_;
  std::string name_;
  EventType type_{EventType::Request};
  ParameterMap params_;
  Brick* originating_brick_{nullptr};
  Brick* handling_brick_{nullptr};
  Port* ingress_port_{nullptr};
  std::optional<TimePoint> deadline_;
};

class ExtensibleEvent : public Event {
public:
  explicit ExtensibleEvent(std::string name,
                           EventType type = EventType::Request,
                           DeliveryGuarantee guarantee = DeliveryGuarantee::BestEffort);

  [[nodiscard]] std::shared_ptr<Event> clone() const override;

  [[nodiscard]] DeliveryGuarantee delivery_guarantee() const noexcept { return guarantee_; }
  void set_delivery_guarantee(DeliveryGuarantee guarantee) noexcept { guarantee_ = guarantee; }

private:
  DeliveryGuarantee guarantee_{DeliveryGuarantee::BestEffort};
};

}  // namespace prism_mw

#endif  // PRISM_MW_EVENT_HPP_
