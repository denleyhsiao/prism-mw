#ifndef PRISM_MW_ARCHITECTURE_HPP_
#define PRISM_MW_ARCHITECTURE_HPP_

#include "prism-mw/brick.hpp"
#include "prism-mw/interfaces.hpp"

#include <cstddef>
#include <memory>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism_mw {

class Architecture : public Brick, public IArchitecture {
public:
  explicit Architecture(std::string name = "Prism Architecture");
  ~Architecture() override = default;

  void start() override;
  void stop() override;
  void handle(const Event& event) override;
  void set_scaffold(std::shared_ptr<Scaffold> scaffold) override;

  void add(std::shared_ptr<Brick> brick) override;
  bool remove(const std::shared_ptr<Brick>& brick) override;

  void weld(Port& port_a, Port& port_b) override;
  void unweld(Port& port_a, Port& port_b) override;

  // Convenience overload matching IEEE TSE 2005 Fig. 7 (`arch.weld(client1, server)`):
  // creates a RequestPort on `requester` and a ReplyPort on `responder`, and welds them.
  std::pair<std::shared_ptr<Port>, std::shared_ptr<Port>> weld(Brick& requester,
                                                                Brick& responder);

  // Convenience overload for symmetric Peer-to-Peer links:
  // creates a PeerPort on `peer_a` and a PeerPort on `peer_b`, and welds them.
  std::pair<std::shared_ptr<Port>, std::shared_ptr<Port>> peer_weld(Brick& peer_a,
                                                                     Brick& peer_b);

  void unweld(Brick& brick_a, Brick& brick_b);

  [[nodiscard]] std::shared_ptr<Brick> find_brick(std::string_view brick_name) const;
  [[nodiscard]] std::vector<std::shared_ptr<Brick>> bricks() const;

protected:
  static std::shared_ptr<Port> attach_port_to_brick(Brick& brick,
                                                    std::string port_name,
                                                    PortType type);
  static std::vector<std::shared_ptr<Port>> ports_of_brick(const Brick& brick);
  static void detach_port_from_brick(Brick& brick, const std::shared_ptr<Port>& port);

private:
  mutable std::shared_mutex mutex_;
  std::vector<std::shared_ptr<Brick>> bricks_;
  std::size_t auto_port_seq_{0};
};

}  // namespace prism_mw

#endif  // PRISM_MW_ARCHITECTURE_HPP_
