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

#include "src/other_tools/just_mr/external_subcommand.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <system_error>

#include <unistd.h>

#include "nlohmann/json.hpp"
#include "src/buildtool/logging/log_level.hpp"
#include "src/buildtool/logging/logger.hpp"
#include "src/other_tools/just_mr/exit_codes.hpp"

namespace {

constexpr auto kExternalPrefix = "jst-";

/// \brief Directory of the running binary, if it can be determined.
[[nodiscard]] auto OwnDirectory(std::string const& argv0)
    -> std::optional<std::filesystem::path> {
    std::error_code ec{};
    auto self = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (not ec and self.is_absolute()) {
        return self.parent_path();
    }
    // fall back to argv[0], if it is a path rather than a bare command name
    if (argv0.find('/') != std::string::npos) {
        auto path = std::filesystem::weakly_canonical(argv0, ec);
        if (not ec) {
            return path.parent_path();
        }
    }
    return std::nullopt;
}

[[nodiscard]] auto IsExecutableFile(std::filesystem::path const& path) -> bool {
    std::error_code ec{};
    return std::filesystem::is_regular_file(path, ec) and not ec and
           ::access(path.c_str(), X_OK) == 0;
}

}  // namespace

auto FindExternalSubcommand(std::string const& name, std::string const& argv0)
    -> std::optional<std::filesystem::path> {
    // only plain names; in particular, no paths
    if (name.empty() or name.find('/') != std::string::npos) {
        return std::nullopt;
    }
    auto const exe_name = std::string{kExternalPrefix} + name;

    if (auto dir = OwnDirectory(argv0)) {
        auto candidate = *dir / exe_name;
        if (IsExecutableFile(candidate)) {
            return candidate;
        }
    }

    if (auto const* path_env = std::getenv("PATH")) {
        std::istringstream dirs{std::string{path_env}};
        std::string dir{};
        while (std::getline(dirs, dir, ':')) {
            if (dir.empty()) {
                // do not implicitly search the working directory
                continue;
            }
            auto candidate = std::filesystem::path{dir} / exe_name;
            if (IsExecutableFile(candidate)) {
                return candidate;
            }
        }
    }
    return std::nullopt;
}

auto CallExternalSubcommand(std::string const& name,
                            std::vector<std::string> const& args,
                            std::string const& argv0) -> int {
    auto path = FindExternalSubcommand(name, argv0);
    if (not path) {
        Logger::Log(LogLevel::Error,
                    "Subcommand '{0}' requires executable '{1}{0}' next to "
                    "jst or in PATH.",
                    name,
                    kExternalPrefix);
        return kExitUnknownCommand;
    }

    std::vector<std::string> cmd{};
    cmd.reserve(args.size() + 1);
    cmd.emplace_back(kExternalPrefix + name);
    cmd.insert(cmd.end(), args.begin(), args.end());
    Logger::Log(LogLevel::Debug,
                "Exec {} as {}",
                path->string(),
                nlohmann::json(cmd).dump());

    std::vector<char*> c_argv{};
    c_argv.reserve(cmd.size() + 1);
    for (auto& arg : cmd) {
        c_argv.push_back(arg.data());
    }
    c_argv.push_back(nullptr);
    // only returns on failure
    ::execv(path->c_str(), c_argv.data());
    Logger::Log(LogLevel::Error,
                "Executing {} failed with:\n{}",
                path->string(),
                strerror(errno));
    return kExitExecError;
}
