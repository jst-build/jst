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

#ifndef INCLUDED_SRC_OTHER_TOOLS_JUST_MR_EXTERNAL_SUBCOMMAND_HPP
#define INCLUDED_SRC_OTHER_TOOLS_JUST_MR_EXTERNAL_SUBCOMMAND_HPP

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// \brief Locate the executable implementing the external subcommand
/// `jst <name>`, i.e., an executable named `jst-<name>`. It is first searched
/// for in the directory of the running jst binary, then in the directories
/// listed in the PATH environment variable.
/// \param name     Name of the subcommand.
/// \param argv0    The argv[0] of the running process, used as fallback to
///                 determine its directory.
/// \returns Path to the executable, or std::nullopt if none was found.
[[nodiscard]] auto FindExternalSubcommand(std::string const& name,
                                          std::string const& argv0)
    -> std::optional<std::filesystem::path>;

/// \brief Replace the current process by the external subcommand
/// `jst <name>`, passing the given arguments unchanged. Only returns on
/// failure, with the exit code to use.
/// \param name     Name of the subcommand.
/// \param args     The arguments following the subcommand name.
/// \param argv0    The argv[0] of the running process.
[[nodiscard]] auto CallExternalSubcommand(std::string const& name,
                                          std::vector<std::string> const& args,
                                          std::string const& argv0) -> int;

#endif  // INCLUDED_SRC_OTHER_TOOLS_JUST_MR_EXTERNAL_SUBCOMMAND_HPP
