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

#include <exception>
#include <utility>

#include "fmt/format.h"

auto ParseDefine(std::string const& define)
    -> expected<nlohmann::ordered_json, std::string> {
    // check for first form: define is a JSON object
    if (define.starts_with('{')) {
        try {
            auto entry = nlohmann::ordered_json::parse(define);
            if (not entry.is_object()) {
                return unexpected<std::string>{fmt::format(
                    "Defines entry {} does not contain a map.", entry.dump())};
            }
            return entry;
        } catch (std::exception const& e) {
            return unexpected<std::string>{
                fmt::format("Parsing defines entry {} failed with error:\n{}",
                            nlohmann::json(define).dump(),
                            e.what())};
        }
    }

    // check for second form: -D<VAR>[=<JSON>]
    auto const pos = define.find('=');
    auto name = define.substr(0, pos);
    if (name.empty()) {
        return unexpected<std::string>{fmt::format(
            "Defines entry {} does not name a variable; expected either "
            "VAR[=JSON] or a JSON object.",
            nlohmann::json(define).dump())};
    }
    auto value = nlohmann::ordered_json(true);
    if (pos != std::string::npos) {
        auto const json_value = define.substr(pos + 1);
        try {
            value = nlohmann::ordered_json::parse(json_value);
        } catch (std::exception const& e) {
            return unexpected<std::string>{fmt::format(
                "Parsing value {} of variable {} failed with error:\n{}\n"
                "The value has to be JSON; for a string, quote it, e.g., "
                "-D{}='{}'",
                nlohmann::json(json_value).dump(),
                nlohmann::json(name).dump(),
                e.what(),
                name,
                nlohmann::json(json_value).dump())};
        }
    }
    auto entry = nlohmann::ordered_json::object();
    entry[std::move(name)] = std::move(value);
    return entry;
}
