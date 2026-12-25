#ifndef PRISM_MW_EXTENSIBLE_HPP_
#define PRISM_MW_EXTENSIBLE_HPP_

#include "prism-mw/architecture.hpp"
#include "prism-mw/component.hpp"
#include "prism-mw/connector.hpp"
#include "prism-mw/event.hpp"
#include "prism-mw/port.hpp"
#include "prism-mw/types.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <vector>

namespace prism_mw {

class ExtensiblePort;

// --- Port Extension: AbstractDistribution (IEEE TSE 2005 Section 5.1, Fig. 4b) ---
class AbstractDistribution {
public:
  virtual ~AbstractDistribution() = default;

  virtual void bind_port(ExtensiblePort* host) noexcept { host_ = host; }
  [[nodiscard]] ExtensiblePort* host_port() const noexcept { return host_; }

  virtual void start() = 0;
  virtual void stop() = 0;
  virtual bool send_event(const Event& event) = 0;

private:
  ExtensiblePort* host_{nullptr};
};

class ExtensiblePort : public Port {
public:
  ExtensiblePort(std::string name,
                 PortType type,
                 std::shared_ptr<AbstractDistribution> distribution = nullptr,
                 Brick* owner = nullptr);
  ~ExtensiblePort() override;

  void start() override;
  void stop() override;

  void set_distribution(std::shared_ptr<AbstractDistribution> distribution);
  [[nodiscard]] std::shared_ptr<AbstractDistribution> distribution() const noexcept {
    return distribution_;
  }

  bool send_outgoing(const Event& event, bool enqueue_locally) override;

  // Invoked by AbstractDistribution when a serialized event arrives over the network (Fig. 3d).
  bool on_remote_event_received(const Event& event);

private:
  std::shared_ptr<AbstractDistribution> distribution_;
};

// --- Component Extension: AbstractComponentSynchronism (Section 6, Fig. 6b) ---
class AbstractComponentSynchronism {
public:
  virtual ~AbstractComponentSynchronism() = default;

  virtual std::optional<Event> send_synchronous(Component& sender,
                                                const Event& request,
                                                std::chrono::milliseconds timeout) = 0;
  virtual bool on_potential_reply(const Event& event) = 0;
};

class CompSynchronism : public AbstractComponentSynchronism {
public:
  std::optional<Event> send_synchronous(Component& sender,
                                        const Event& request,
                                        std::chrono::milliseconds timeout) override;
  bool on_potential_reply(const Event& event) override;

private:
  struct PendingWaiter {
    bool completed{false};
    std::optional<Event> reply;
  };

  std::mutex mutex_;
  std::condition_variable cv_;
  std::map<std::uint64_t, std::shared_ptr<PendingWaiter>> pending_;
};

class ExtensibleComponent : public Component {
public:
  explicit ExtensibleComponent(std::string name,
                               std::unique_ptr<AbstractImplementation> impl = nullptr,
                               BrickStyle style = BrickStyle::Default);
  ~ExtensibleComponent() override = default;

  void set_synchronism(std::shared_ptr<AbstractComponentSynchronism> sync);
  [[nodiscard]] std::shared_ptr<AbstractComponentSynchronism> synchronism() const noexcept {
    return synchronism_;
  }

  // Meta-level architectural awareness hook (Section 5.3, Fig. 4d)
  void set_architecture_context(IArchitecture* arch) noexcept { arch_context_ = arch; }
  [[nodiscard]] IArchitecture* architecture_context() const noexcept { return arch_context_; }

  // Blocks until matching reply arrives (requires synchronism extension; defaults to 5s timeout).
  std::optional<Event> send_request_sync(
      Event request,
      std::chrono::milliseconds timeout = std::chrono::milliseconds{5000});

  void handle(const Event& event) override;

private:
  std::shared_ptr<AbstractComponentSynchronism> synchronism_;
  IArchitecture* arch_context_{nullptr};
};

// --- Connector Extension: AbstractHandler (Section 6, Fig. 6a) ---
class AbstractHandler {
public:
  virtual ~AbstractHandler() = default;
  virtual void route(const Event& event,
                     const std::vector<std::shared_ptr<Port>>& ports) = 0;
};

class PolicyRoutingHandler : public AbstractHandler {
public:
  explicit PolicyRoutingHandler(RoutingPolicy policy) noexcept : policy_(policy) {}

  void route(const Event& event,
             const std::vector<std::shared_ptr<Port>>& ports) override;

private:
  RoutingPolicy policy_;
  std::atomic<std::size_t> unicast_cursor_{0};
};

class ExtensibleConnector : public Connector {
public:
  explicit ExtensibleConnector(std::string name,
                               BrickStyle style = BrickStyle::Default,
                               std::shared_ptr<AbstractHandler> handler = nullptr);
  ~ExtensibleConnector() override = default;

  void set_routing_handler(std::shared_ptr<AbstractHandler> handler);
  [[nodiscard]] std::shared_ptr<AbstractHandler> routing_handler() const noexcept {
    return handler_;
  }

  void handle(const Event& event) override;

private:
  std::shared_ptr<AbstractHandler> handler_;
};

// --- Architecture Extension: AbstractTopology & ExtensibleArchitecture (Section 6, Fig. 2 & 6d) ---
class AbstractTopology {
public:
  virtual ~AbstractTopology() = default;
  virtual void validate_weld(const Port& port_a, const Port& port_b) const = 0;
};

class C2Topology : public AbstractTopology {
public:
  void validate_weld(const Port& port_a, const Port& port_b) const override;
};

class ClientServerTopology : public AbstractTopology {
public:
  void validate_weld(const Port& port_a, const Port& port_b) const override;
};

class PipeAndFilterTopology : public AbstractTopology {
public:
  void validate_weld(const Port& port_a, const Port& port_b) const override;
};

class P2PTopology : public AbstractTopology {
public:
  void validate_weld(const Port& port_a, const Port& port_b) const override;
};

// ExtensibleArchitecture implements both IArchitecture (via Architecture) and IComponent,
// supporting style-enforced topology validation and hierarchical subarchitecture composition.
class ExtensibleArchitecture : public Architecture, public IComponent {
public:
  explicit ExtensibleArchitecture(std::string name = "Extensible Architecture",
                                  std::shared_ptr<AbstractTopology> topology = nullptr);
  ~ExtensibleArchitecture() override = default;

  void set_topology(std::shared_ptr<AbstractTopology> topology);
  [[nodiscard]] std::shared_ptr<AbstractTopology> topology() const noexcept { return topology_; }

  void weld(Port& port_a, Port& port_b) override;
  using Architecture::weld;

  // Hierarchical composition: external ports & mapping to internal bricks
  std::shared_ptr<Port> add_external_port(std::shared_ptr<Port> port);
  std::shared_ptr<Port> create_external_port(std::string port_name, PortType type);
  bool remove_external_port(const std::shared_ptr<Port>& port);
  [[nodiscard]] std::vector<std::shared_ptr<Port>> external_ports() const;

  void bind_external_port(const std::shared_ptr<Port>& external_port,
                          const std::shared_ptr<Brick>& internal_target);

  void send(const Event& event) override;
  void handle(const Event& event) override;

private:
  std::shared_ptr<AbstractTopology> topology_;
  mutable std::shared_mutex ext_mutex_;
  std::vector<std::shared_ptr<Port>> external_ports_;
  std::map<Port*, std::weak_ptr<Brick>> port_bindings_;
};

// --- StyleFactory Utility (Section 6.1, Fig. 6e & Fig. 7) ---
class StyleFactory {
public:
  [[nodiscard]] static std::shared_ptr<ExtensibleArchitecture> generate_architecture(
      std::string name,
      ArchitectureStyle style);

  [[nodiscard]] static std::shared_ptr<ExtensibleComponent> generate_component(
      std::string name,
      BrickStyle style,
      std::unique_ptr<AbstractImplementation> impl = nullptr);

  [[nodiscard]] static std::shared_ptr<ExtensibleConnector> generate_connector(
      std::string name,
      BrickStyle style,
      RoutingPolicy policy = RoutingPolicy::Default);
};

}  // namespace prism_mw

#endif  // PRISM_MW_EXTENSIBLE_HPP_
