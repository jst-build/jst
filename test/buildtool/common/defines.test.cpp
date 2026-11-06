// Copyright 2026 The jst-build authors.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "src/buildtool/common/defines.hpp"

#include <string>

#include "catch2/catch_test_macros.hpp"
#include "nlohmann/json.hpp"

namespace {
[[nodiscard]] auto Parsed(std::string const& define) -> nlohmann::json {
    auto result = ParseDefine(define);
    REQUIRE(result);
    return nlohmann::json(*result);
}
}  // namespace

TEST_CASE("JSON object", "[defines]") {
    CHECK(Parsed(R"({"FOO": true, "BAR": ["x"]})") ==
          nlohmann::json::parse(R"({"FOO": true, "BAR": ["x"]})"));
    CHECK(Parsed("{}") == nlohmann::json::object());
    CHECK(not ParseDefine("{"));
    CHECK(not ParseDefine(R"({"FOO": )"));
}

TEST_CASE("Bare variable defaults to true", "[defines]") {
    CHECK(Parsed("FOO") == nlohmann::json::parse(R"({"FOO": true})"));
}

TEST_CASE("Variable with JSON value", "[defines]") {
    CHECK(Parsed("FOO=true") == nlohmann::json::parse(R"({"FOO": true})"));
    CHECK(Parsed("FOO=false") == nlohmann::json::parse(R"({"FOO": false})"));
    CHECK(Parsed("FOO=null") == nlohmann::json::parse(R"({"FOO": null})"));
    CHECK(Parsed("FOO=42") == nlohmann::json::parse(R"({"FOO": 42})"));
    CHECK(Parsed(R"(FOO="bar")") == nlohmann::json::parse(R"({"FOO": "bar"})"));
    CHECK(Parsed(R"(TOOLCHAIN_CONFIG={"FAMILY":"gnu"})") ==
          nlohmann::json::parse(R"({"TOOLCHAIN_CONFIG": {"FAMILY": "gnu"}})"));
    // only the first '=' separates name and value
    CHECK(Parsed(R"(FOO="a=b")") == nlohmann::json::parse(R"({"FOO": "a=b"})"));
}

TEST_CASE("Invalid defines", "[defines]") {
    CHECK(not ParseDefine(""));
    CHECK(not ParseDefine("=true"));
    CHECK(not ParseDefine("FOO="));
    CHECK(not ParseDefine("FOO=bar"));
    auto result = ParseDefine("FOO=bar");
    REQUIRE(not result);
    CHECK(result.error().find(R"(-DFOO='"bar"')") != std::string::npos);
}
