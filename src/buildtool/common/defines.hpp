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

#ifndef INCLUDED_SRC_BUILDTOOL_COMMON_DEFINES_HPP
#define INCLUDED_SRC_BUILDTOOL_COMMON_DEFINES_HPP

#include <string>

#include "nlohmann/json.hpp"
#include "src/utils/cpp/expected.hpp"

/// \brief Parse the value of a single -D/--defines option into a JSON object.
/// Two forms are accepted:
///  - a JSON object, if the value starts with '{', taken as is;
///  - VAR[=JSON], defining the single variable VAR to the given JSON value,
///    or to true if the '=JSON' part is missing.
/// \returns The JSON object, or an error message.
[[nodiscard]] auto ParseDefine(std::string const& define)
    -> expected<nlohmann::ordered_json, std::string>;

#endif  // INCLUDED_SRC_BUILDTOOL_COMMON_DEFINES_HPP
