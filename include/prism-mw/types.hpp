#ifndef PRISM_MW_TYPES_HPP_
#define PRISM_MW_TYPES_HPP_

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace prism_mw {

enum class EventType : std::uint8_t {
  Request = 0,
  Reply = 1,
  Peer = 2,
};

enum class PortType : std::uint8_t {
  Request = 0,
  Reply = 1,
  Peer = 2,
};

enum class BrickStyle : std::uint8_t {
  Default = 0,
  Client,
  Server,
  C2Component,
  C2Connector,
  Filter,
  Pipe,
  PeerComponent,
  PeerConnector,
};

enum class ArchitectureStyle : std::uint8_t {
  Default = 0,
  C2,
  ClientServer,
  PipeAndFilter,
  PeerToPeer,
};

enum class RoutingPolicy : std::uint8_t {
  Default = 0,            // Request -> Request ports, Reply -> Reply ports, Peer -> Peer ports
  UnidirectionalBroadcast,
  BidirectionalBroadcast,
  Unicast,
};

enum class DeliveryGuarantee : std::uint8_t {
  BestEffort = 0,
  AtMostOnce,
  AtLeastOnce,
  ExactlyOnce,
};

class TopologyViolationError : public std::logic_error {
public:
  using std::logic_error::logic_error;
};

class ISerializable {
public:
  virtual ~ISerializable() = default;
  [[nodiscard]] virtual std::vector<std::byte> serialize() const = 0;
};

[[nodiscard]] constexpr std::string_view to_string(EventType type) noexcept {
  switch (type) {
    case EventType::Request:
      return "Request";
    case EventType::Reply:
      return "Reply";
    case EventType::Peer:
      return "Peer";
  }
  return "Unknown";
}

[[nodiscard]] constexpr std::string_view to_string(PortType type) noexcept {
  switch (type) {
    case PortType::Request:
      return "RequestPort";
    case PortType::Reply:
      return "ReplyPort";
    case PortType::Peer:
      return "PeerPort";
  }
  return "UnknownPort";
}

[[nodiscard]] constexpr std::string_view to_string(BrickStyle style) noexcept {
  switch (style) {
    case BrickStyle::Default:
      return "Default";
    case BrickStyle::Client:
      return "Client";
    case BrickStyle::Server:
      return "Server";
    case BrickStyle::C2Component:
      return "C2Component";
    case BrickStyle::C2Connector:
      return "C2Connector";
    case BrickStyle::Filter:
      return "Filter";
    case BrickStyle::Pipe:
      return "Pipe";
    case BrickStyle::PeerComponent:
      return "PeerComponent";
    case BrickStyle::PeerConnector:
      return "PeerConnector";
  }
  return "UnknownStyle";
}

}  // namespace prism_mw

#endif  // PRISM_MW_TYPES_HPP_
