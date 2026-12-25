#include "prism-mw/prism-mw.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace prism_mw::testing {

struct CustomPayload {
  int x{0};
  std::string tag;
};

TEST(AddressTest, BasicOperationsAndComparison) {
  constexpr Address invalid;
  EXPECT_FALSE(invalid.is_valid());
  EXPECT_EQ(invalid.id(), -1);
  EXPECT_EQ(invalid.to_dotted_string(), "invalid");

  constexpr Address addr(10);
  EXPECT_TRUE(addr.is_valid());
  EXPECT_EQ(addr.id(), 10);
  EXPECT_EQ(addr.next(), Address{11});
  EXPECT_EQ(addr.prev(), Address{9});
  EXPECT_LT(addr, addr.next());
}

TEST(AddressTest, DottedIpStyleParsingAndFormatting) {
  const auto parsed = Address::parse_dotted("192.168.1.10");
  ASSERT_TRUE(parsed.has_value());
  EXPECT_EQ(parsed->to_dotted_string(), "192.168.1.10");

  EXPECT_FALSE(Address::parse_dotted("192.168.1").has_value());
  EXPECT_FALSE(Address::parse_dotted("192.168.1.256").has_value());
  EXPECT_FALSE(Address::parse_dotted("192.168.1.1.5").has_value());
  EXPECT_FALSE(Address::parse_dotted("abc.def.0.1").has_value());
}

TEST(EventTest, SafeStringKeyLookupAndTypedParameters) {
  Event evt("Compute", EventType::Request);
  EXPECT_EQ(evt.name(), "Compute");
  EXPECT_EQ(evt.type(), EventType::Request);

  // Use dynamically constructed temporary strings to verify value-based key comparison
  // (regression test for legacy std::map<const char*, ...> pointer comparison bug).
  {
    std::string dynamic_key = "left";
    EXPECT_TRUE(evt.add_parameter(dynamic_key.c_str(), 42));
  }
  {
    std::string lookup_key = "left";
    EXPECT_TRUE(evt.has_parameter(lookup_key));
    ASSERT_TRUE(evt.get_parameter<int>(lookup_key.c_str()).has_value());
    EXPECT_EQ(*evt.get_parameter<int>(lookup_key), 42);
    EXPECT_EQ(*evt.get_parameter<std::int64_t>(lookup_key), 42);
  }

  // Duplicate add_parameter returns false safely instead of crashing via assert
  EXPECT_FALSE(evt.add_parameter("left", 99));
  EXPECT_EQ(*evt.get_parameter<int>("left"), 42);

  // set_parameter overwrites cleanly
  evt.set_parameter("left", 100);
  EXPECT_EQ(*evt.get_parameter<int>("left"), 100);

  // String literal decays safely to std::string
  evt.set_parameter("label", "sensor-alpha");
  ASSERT_TRUE(evt.get_parameter<std::string>("label").has_value());
  EXPECT_EQ(*evt.get_parameter<std::string>("label"), "sensor-alpha");

  // Custom C++ struct via std::any
  evt.set_parameter("custom", CustomPayload{7, "ok"});
  const auto custom = evt.get_parameter<CustomPayload>("custom");
  ASSERT_TRUE(custom.has_value());
  EXPECT_EQ(custom->x, 7);
  EXPECT_EQ(custom->tag, "ok");

  // Missing key or wrong type returns std::nullopt safely
  EXPECT_FALSE(evt.get_parameter<int>("non_existent").has_value());
  EXPECT_FALSE(evt.get_parameter<double>("label").has_value());

  EXPECT_TRUE(evt.remove_parameter("left"));
  EXPECT_FALSE(evt.has_parameter("left"));
}

TEST(EventTest, WireSerializationRoundTrip) {
  Event original("Telemetry", EventType::Reply);
  original.set_correlation_id(777);
  original.set_parameter("count", 123456);
  original.set_parameter("ratio", 3.14159);
  original.set_parameter("ok", true);
  original.set_parameter("node", "edge-01");
  original.set_parameter("raw", std::vector<std::byte>{std::byte{0xAA}, std::byte{0x55}});

  const auto bytes = original.serialize();
  const auto restored = Event::deserialize(bytes);
  ASSERT_TRUE(restored.has_value());

  EXPECT_EQ(restored->id(), original.id());
  EXPECT_EQ(restored->correlation_id(), std::optional<std::uint64_t>{777});
  EXPECT_EQ(restored->name(), "Telemetry");
  EXPECT_EQ(restored->type(), EventType::Reply);
  EXPECT_EQ(restored->get_parameter<int>("count"), 123456);
  EXPECT_NEAR(restored->get_parameter<double>("ratio").value_or(0.0), 3.14159, 1e-9);
  EXPECT_EQ(restored->get_parameter<bool>("ok"), true);
  EXPECT_EQ(restored->get_parameter<std::string>("node"), "edge-01");

  const auto raw = restored->get_parameter<std::vector<std::byte>>("raw");
  ASSERT_TRUE(raw.has_value());
  ASSERT_EQ(raw->size(), 2U);
  EXPECT_EQ((*raw)[0], std::byte{0xAA});
  EXPECT_EQ((*raw)[1], std::byte{0x55});
}

}  // namespace prism_mw::testing
