#include <catch2/catch_test_macros.hpp>

#include "kestrel/kestrel.hpp"

TEST_CASE("core library links") { REQUIRE(kestrel::version() == "0.1.0"); }
