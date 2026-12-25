#ifndef PRISM_MW_CONNECTOR_HPP_
#define PRISM_MW_CONNECTOR_HPP_

#include "prism_mw/brick.hpp"
#include "prism_mw/interfaces.hpp"

#include <memory>
#include <shared_mutex>
#include <string>
#include <vector>

namespace prism_mw {

class Connector : public Brick, public IConnector {
public:
  explicit Connector(std::string name, BrickStyle style = BrickStyle::Default);
  ~Connector() override = default;

  void start() override;
  void stop() override;
  void handle(const Event& event) override;
  void set_scaffold(std::shared_ptr<Scaffold> scaffold) override;

  std::shared_ptr<Port> add_port(std::shared_ptr<Port> port);
  std::shared_ptr<Port> create_port(std::string port_name, PortType type);
  bool remove_port(const std::shared_ptr<Port>& port);
  [[nodiscard]] std::vector<std::shared_ptr<Port>> ports() const;

private:
  mutable std::shared_mutex mutex_;
  std::vector<std::shared_ptr<Port>> ports_;
};

}  // namespace prism_mw

#endif  // PRISM_MW_CONNECTOR_HPP_
