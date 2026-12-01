#include "cxx.hpp"

#include <memory>
#include <stdexcept>
#include <string>

namespace {
class Greeter {
  public:
    virtual ~Greeter() = default;
    [[nodiscard]] virtual auto Greet() const -> std::string = 0;
};

class CxxGreeter final : public Greeter {
  public:
    [[nodiscard]] auto Greet() const -> std::string override {
        return "hello from C++";
    }
};
}  // namespace

extern "C" const char* cxx_greeting(void) {
    static std::string greeting{};
    try {
        std::unique_ptr<Greeter> greeter = std::make_unique<CxxGreeter>();
        greeting = greeter->Greet();
    } catch (std::exception const&) {
        greeting = "error";
    }
    return greeting.c_str();
}
