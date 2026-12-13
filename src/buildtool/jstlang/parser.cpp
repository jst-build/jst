// Copyright 2025 Huawei Cloud Computing Technology Co., Ltd.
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

#include "src/buildtool/jstlang/parser.hpp"

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "src/buildtool/jstlang/ast/ast.hpp"
#include "src/buildtool/jstlang/ast/traversal.hpp"
#include "src/buildtool/jstlang/file_data.hpp"
#include "src/buildtool/jstlang/lexer.hpp"
#include "src/buildtool/jstlang/ref.hpp"
#include "src/buildtool/jstlang/static_error.hpp"

namespace {

class ParserException : public jstlang::CompilerException {
  public:
    explicit ParserException(std::string const& message,
                             jstlang::Location loc = {})
        : jstlang::CompilerException("Parser", message, loc) {}
};

using BinaryOp = jstlang::BinaryOperationNode::Type;
using UnaryOp = jstlang::UnaryOperationNode::Type;

constexpr int kApplyPriority = 2;  // Function calls and indexing.
constexpr int kUnaryPriority = 4;  // Logical and bitwise negation, unary + -
constexpr int kMaxPriority = 15;   // higher than any other precedence

std::unordered_map<std::string, BinaryOp> const kBinaryMap = {
    {"-",
     BinaryOp::Plus},  // we treat binaryop minus as plus wrapped by unary minus
    {"+", BinaryOp::Plus},
    {"==", BinaryOp::Equal},
    {"!=", BinaryOp::Equal},
    {"&&", BinaryOp::And},
    {"||", BinaryOp::Or},
    {"*", BinaryOp::Multiplication}};

std::unordered_map<std::string, UnaryOp> const kUnaryMap = {
    {"!", UnaryOp::Not},
    {"-", UnaryOp::Minus},
};

std::unordered_map<BinaryOp, unsigned> const kPrecedenceMap = {
    {BinaryOp::Plus, 6},
    {BinaryOp::Equal, 9},
    {BinaryOp::And, 10},
    {BinaryOp::Or, 14},
    {BinaryOp::Multiplication, 5}};

[[nodiscard]] auto OpIsBinary(std::string const& opr)
    -> std::optional<BinaryOp> {
    auto itr = kBinaryMap.find(opr);
    if (itr == kBinaryMap.end()) {
        return std::nullopt;
    }
    return itr->second;
}

[[nodiscard]] auto OpIsUnary(std::string const& opr) -> std::optional<UnaryOp> {
    auto itr = kUnaryMap.find(opr);
    if (itr == kUnaryMap.end()) {
        return std::nullopt;
    }
    return itr->second;
}

[[nodiscard]] auto CreateLocation(const jstlang::Token& begin,
                                  jstlang::SourceFile const* origin)
    -> jstlang::Location {
    return {.source = origin,
            .line = static_cast<std::uint32_t>(begin.line),
            .column = static_cast<std::uint32_t>(begin.column),
            .column_end = static_cast<std::uint32_t>(begin.column)};
}

[[nodiscard]] auto CreateLocation(const jstlang::Token& begin,
                                  const jstlang::Token& end,
                                  jstlang::SourceFile const* origin)
    -> jstlang::Location {
    return {.source = origin,
            .line = static_cast<std::uint32_t>(begin.line),
            .column = static_cast<std::uint32_t>(begin.column),
            .column_end = static_cast<std::uint32_t>(
                begin.column <= end.column ? end.column : 0UL)};
}

[[nodiscard]] auto CreateLocation(const jstlang::Token& begin,
                                  const jstlang::ASTNodePtr& end,
                                  jstlang::SourceFile const* origin)
    -> jstlang::Location {

    if (end == nullptr) {
        throw ParserException("Empty AST node while creating location");
    }

    return {.source = origin,
            .line = static_cast<std::uint32_t>(begin.line),
            .column = static_cast<std::uint32_t>(begin.column),
            .column_end = begin.column <= end->GetLocation().column_end
                              ? end->GetLocation().column_end
                              : 0U};
}

[[nodiscard]] auto MakeOperationNode(jstlang::Location const& loc,
                                     jstlang::ASTNodePtr const& lhs,
                                     jstlang::ASTNodePtr const& rhs,
                                     BinaryOp bop,
                                     bool negate,
                                     bool minus) -> jstlang::ASTNodePtr {
    jstlang::ValueType eval_type = jstlang::ValueType::Any;
    auto rhs_node = rhs;
    switch (bop) {
        case BinaryOp::Equal:
        case BinaryOp::And:
        case BinaryOp::Or:
            eval_type = jstlang::ValueType::Bool;
            break;
        case BinaryOp::Multiplication:
            eval_type = jstlang::ValueType::Number;
            break;
        case BinaryOp::Plus:
            if (minus) {
                rhs_node = std::make_shared<jstlang::UnaryOperationNode>(
                    loc, jstlang::UnaryOperationNode::Type::Minus, rhs);
                eval_type = jstlang::ValueType::Number;
            }
            else {
                eval_type = jstlang::ValueType::Any;
            }
            break;
        default:
            throw ParserException("Unsupported binary operator", loc);
    }

    jstlang::ASTNodePtr node = std::make_shared<jstlang::BinaryOperationNode>(
        loc, bop, lhs, std::move(rhs_node), eval_type);

    if (negate) {
        node = std::make_shared<jstlang::UnaryOperationNode>(
            loc, jstlang::UnaryOperationNode::Type::Not, std::move(node));
    }

    return node;
}

[[nodiscard]] auto Unexpected(const jstlang::Token& tok,
                              const std::string& msg,
                              jstlang::SourceFile const* origin)
    -> ParserException {
    std::ostringstream strs;
    strs << origin->location.ToString() << "(" << tok.line << ":" << tok.column
         << ")"
         << " unexpected " << "(" << tok.type << ":" << tok.value << ")"
         << " while " << msg;
    return ParserException{strs.str()};
}

}  // namespace

namespace jstlang {

class NativeParser {
  public:
    NativeParser(gsl::not_null<ASTContext*> const& context,
                 FileReader reader,
                 std::vector<SourceFile const*> import_chain,
                 bool defer_imports = false,
                 RepoResolver repos = nullptr)
        : context_{context},
          reader_{std::move(reader)},
          import_chain_{std::move(import_chain)},
          defer_imports_{defer_imports},
          repos_{std::move(repos)} {}
    NativeParser(const NativeParser&) = delete;
    NativeParser(NativeParser&&) = delete;
    ~NativeParser() = default;

    auto operator=(const NativeParser&) = delete;
    auto operator=(NativeParser&&) = delete;

    [[nodiscard]] auto ParseFile(FileLocation const& location) -> ASTNodePtr;

    [[nodiscard]] auto ParseData(FileLocation location,
                                 std::string content) -> ASTNodePtr;

  private:
    class TokenStream {
      public:
        TokenStream() = default;
        explicit TokenStream(Tokens tokens) : tokens_{std::move(tokens)} {}

        void Advance();
        [[nodiscard]] auto Size() const -> std::size_t;
        [[nodiscard]] auto Peek() const -> Token const&;
        [[nodiscard]] auto PeekNext() const -> Token const&;
        [[nodiscard]] auto Pop() -> Token const&;
        auto PopCheck(TokenType token_type,
                      char const* data = nullptr) -> Token const&;

      private:
        Tokens tokens_{};
        std::size_t pos_{};
    };

    gsl::not_null<ASTContext*> context_;
    FileReader reader_;
    std::vector<SourceFile const*> import_chain_;
    bool defer_imports_{};
    RepoResolver repos_;
    TokenStream tokens_{};

    /// \brief Throw if file is already in the import chain.
    void CheckImportCycle(FileLocation const& location) const;
    /// \brief Location of a file imported from the current file, from the
    /// repository bound to the given name (if any), see Parser.
    [[nodiscard]] auto ResolveImport(std::optional<std::string> const& repo,
                                     std::string const& file,
                                     Location const& loc) const -> FileLocation;
    [[nodiscard]] auto ParseSource(SourceFile const& source) -> ASTNodePtr;
    [[nodiscard]] auto Parse(unsigned priority) -> ASTNodePtr;
    [[nodiscard]] auto ParseSimple() -> ASTNodePtr;
    [[nodiscard]] auto ParseInfix(ASTNodePtr const& prev_node,
                                  Token const& curr_token,
                                  unsigned priority) -> ASTNodePtr;
    [[nodiscard]] auto ParseContent(Token const& begin) -> ASTNodePtr;
    [[nodiscard]] auto ParseLocalImport() -> ASTNodePtr;
    template <class TParams>
        requires(std::same_as<TParams, FuncNode::params_t> ||
                 std::same_as<TParams, CallNode::params_t>)
    [[nodiscard]] auto ParseArgs() -> TParams;
    [[nodiscard]] auto ParseFuncArgs() -> FuncNode::params_t;
    [[nodiscard]] auto ParseCallArgs() -> CallNode::params_t;
};

void NativeParser::TokenStream::Advance() {
    ++pos_;
}

auto NativeParser::TokenStream::Size() const -> std::size_t {
    if (pos_ > tokens_.size()) {
        return 0;
    }
    return tokens_.size() - pos_;
}

auto NativeParser::TokenStream::Peek() const -> Token const& {
    if (Size() < 1) {
        throw std::out_of_range("No token available");
    }
    return tokens_.at(pos_);
}

auto NativeParser::TokenStream::PeekNext() const -> Token const& {
    if (Size() < 2) {
        throw std::out_of_range("No next token available");
    }
    return tokens_.at(pos_ + 1);
}

auto NativeParser::TokenStream::Pop() -> Token const& {
    auto const& tok = Peek();
    Advance();
    return tok;
}

auto NativeParser::TokenStream::PopCheck(TokenType token_type,
                                         char const* data) -> Token const& {
    auto const& token = Pop();
    if (token.type != token_type) {
        std::ostringstream stream;
        stream << "(" << token.line << ":" << token.column << ")"
               << "expecting token " << token_type << " but got " << token.type;
        throw ASTParseError(stream.str());
    }
    if (data != nullptr && token.value != data) {
        std::ostringstream stream;
        stream << "(" << token.line << ":" << token.column << ")"
               << "expecting value " << data << " but got " << token.value;
        throw ASTParseError(stream.str());
    }
    return token;
}

auto NativeParser::ParseFile(FileLocation const& location) -> ASTNodePtr {
    try {
        CheckImportCycle(location);
        auto content =
            reader_ ? reader_(location) : std::optional<std::string>{};
        if (not content) {
            throw ParserException{"Failed to read file " + location.ToString() +
                                  "."};
        }
        return ParseSource(context_->AddSource(location, *std::move(content)));
    } catch (ASTParseError const&) {
        throw;
    } catch (std::exception const& e) {
        throw ASTParseError{e.what()};
    }
}

auto NativeParser::ParseData(FileLocation location,
                             std::string content) -> ASTNodePtr {
    try {
        CheckImportCycle(location);
        return ParseSource(
            context_->AddSource(std::move(location), std::move(content)));
    } catch (ASTParseError const&) {
        throw;
    } catch (std::exception const& e) {
        throw ASTParseError{e.what()};
    }
}

auto NativeParser::ResolveImport(std::optional<std::string> const& repo,
                                 std::string const& file,
                                 Location const& loc) const -> FileLocation {
    if (file.empty()) {
        throw ParserException{"Cannot import empty file name.", loc};
    }
    auto const& from = import_chain_.back()->location;
    if (not repo) {
        return from.Resolve(file);
    }
    if (not repos_) {
        throw ParserException{
            "Imports from other repositories are not supported here.", loc};
    }
    auto global_repo = repos_(from.repo, *repo);
    if (not global_repo) {
        throw ParserException{
            "Repository " + QuoteRefSegment(*repo, RefSegment::Repo) +
                " is not bound by repository " +
                QuoteRefSegment(from.repo, RefSegment::Repo) + ".",
            loc};
    }
    return from.ResolveIn(*std::move(global_repo), file);
}

void NativeParser::CheckImportCycle(FileLocation const& location) const {
    auto import_it = std::find_if(import_chain_.begin(),
                                  import_chain_.end(),
                                  [&location](auto const* source) {
                                      return source->location == location;
                                  });
    if (import_it == import_chain_.end()) {
        return;
    }
    // compute cycle graph and throw exception
    auto oss = std::ostringstream{};
    oss << ",-> " << (*import_it)->location.ToString() << "\n";
    while (std::distance(++import_it, import_chain_.end()) > 1) {
        oss << "|   " << (*import_it)->location.ToString() << "\n";
    }
    if (import_it == import_chain_.end()) {
        oss << "`---'\n";
    }
    else {
        oss << "`-- " << (*import_it)->location.ToString() << "\n";
    }
    throw ParserException{"Detected cycle in import chain.\n" + oss.str()};
}

auto NativeParser::ParseSource(SourceFile const& source) -> ASTNodePtr {
    auto lexer = Lexer{&source};
    tokens_ = TokenStream{lexer.Tokenize()};
    import_chain_.emplace_back(&source);
    auto expr = Parse(kMaxPriority);
    // a file contains exactly one expression
    if (auto const& next = tokens_.Peek();
        next.type != TokenType::END_OF_FILE) {
        throw ParserException{"Expected end of file after the expression.",
                              CreateLocation(next, import_chain_.back())};
    }
    import_chain_.pop_back();
    return expr;
}

[[nodiscard]] auto NativeParser::Parse(unsigned priority) -> ASTNodePtr {
    if (auto ast = ParseLocalImport()) {
        return ast;
    }
    auto const begin = tokens_.Peek();
    ASTNodePtr const lhs = ParseSimple();
    return ParseInfix(lhs, begin, priority);
}

[[nodiscard]] auto NativeParser::ParseSimple() -> ASTNodePtr {
    Token tok = tokens_.Pop();
    switch (tok.type) {
        case TokenType::ASSERT:
        case TokenType::BRACE_R:
        case TokenType::BRACKET_R:
        case TokenType::COMMA:
        case TokenType::DOT:
        case TokenType::ELSE:
        case TokenType::ERROR:
        case TokenType::FOR:
        case TokenType::FUNCTION:
        case TokenType::IF:
        case TokenType::IN:
        case TokenType::IMPORT:
        case TokenType::PAREN_R:
        case TokenType::SEMICOLON:
        case TokenType::THEN:
        case TokenType::END_OF_FILE:
            throw Unexpected(tok, "parsing terminal", import_chain_.back());

        // parse unary operator
        case TokenType::OPERATOR: {
            auto uop = OpIsUnary(tok.value);
            if (!uop) {
                throw ParserException(
                    "only support unary operator \"!\" and \"-\", but "
                    "got:" +
                        tok.value,
                    CreateLocation(tok, import_chain_.back()));
            }
            jstlang::UnaryOperationNode::Type unary_type{};
            auto value_type = jstlang::ValueType::Any;
            if (*uop == UnaryOp::Not) {
                unary_type = jstlang::UnaryOperationNode::Type::Not;
                value_type = jstlang::ValueType::Bool;
            }
            else if (*uop == UnaryOp::Minus) {
                unary_type = jstlang::UnaryOperationNode::Type::Minus;
                value_type = jstlang::ValueType::Number;
            }
            auto expr = Parse(kUnaryPriority);

            return std::make_shared<jstlang::UnaryOperationNode>(
                CreateLocation(tok, expr, import_chain_.back()),
                unary_type,
                std::move(expr),
                value_type);
        }

        // begin of the description
        case TokenType::BRACE_L: {
            return ParseContent(tokens_.Peek());
        }

        case TokenType::BRACKET_L: {
            tok = tokens_.Peek();
            if (tok.type == TokenType::BRACKET_R) {
                tokens_.Advance();
                return std::make_shared<jstlang::ListNode>(
                    CreateLocation(tok, import_chain_.back()),
                    jstlang::ListNode::items_t{});
            }
            ASTNodePtr first = Parse(kMaxPriority);
            bool got_comma = false;
            tok = tokens_.Peek();
            if (!got_comma && tok.type == TokenType::COMMA) {
                tok = tokens_.Pop();
                got_comma = true;
            }

            if (tok.type == TokenType::FOR) {
                // It's a for comprehension
                tok = tokens_.Pop();
                Token id_tok = tokens_.PopCheck(TokenType::IDENTIFIER);
                tokens_.PopCheck(TokenType::IN);
                ASTNodePtr range = Parse(kMaxPriority);
                tokens_.PopCheck(TokenType::BRACKET_R);
                return std::make_shared<jstlang::ForEachNode>(
                    CreateLocation(tok, tokens_.Peek(), import_chain_.back()),
                    std::move(id_tok.value),
                    std::move(range),
                    std::move(first));
            }

            // only elements
            jstlang::ListNode::items_t items{};

            items.emplace_back(first);
            while (true) {
                tok = tokens_.Peek();
                // close bracket
                if (tok.type == TokenType::BRACKET_R) {
                    tokens_.Advance();
                    return std::make_shared<jstlang::ListNode>(
                        CreateLocation(
                            tok, tokens_.Peek(), import_chain_.back()),
                        std::move(items));
                }
                if (!got_comma) {
                    throw ParserException(
                        "expected a comma before next array element.",
                        CreateLocation(tok, import_chain_.back()));
                }
                ASTNodePtr const expr = Parse(kMaxPriority);
                tok = tokens_.Peek();
                if (tok.type == TokenType::COMMA) {
                    got_comma = true;
                    tok = tokens_.Pop();
                }
                items.emplace_back(expr);
            }
        }

        case TokenType::PAREN_L: {
            // paren can appear in many situations
            // eg. f(a,b);jst.at("");
            // (1+2) *3
            // local f(a,b) = ....
            // import ("dir/"+ env + "....jst")
            // let other node to deal with it;
            auto body = Parse(kMaxPriority);
            tokens_.PopCheck(TokenType::PAREN_R);
            return body;
        }

        // Literals
        case TokenType::FLOAT:
        case TokenType::INTEGER:
        case TokenType::NUMBER:
            return std::make_shared<jstlang::NumberNode>(
                CreateLocation(tok, import_chain_.back()),
                std::stod(tok.value));
        case TokenType::STRING_SINGLE:
        case TokenType::STRING_DOUBLE:
        case TokenType::TEXT_BLOCK:
            return std::make_shared<jstlang::StringNode>(
                CreateLocation(tok, import_chain_.back()), tok.value);
        case TokenType::REF_STRING:
            return std::make_shared<jstlang::RefNode>(
                CreateLocation(tok, import_chain_.back()),
                jstlang::DecodeRefString(tok.value,
                                         jstlang::RefContext::Target,
                                         jstlang::RefSyntax::Legacy));
        case TokenType::VAR_STRING:
            return std::make_shared<jstlang::VarNode>(
                CreateLocation(tok, import_chain_.back()), tok.value);
        case TokenType::FALSE:
            return std::make_shared<jstlang::BoolNode>(
                CreateLocation(tok, import_chain_.back()), false);
        case TokenType::TRUE:
            return std::make_shared<jstlang::BoolNode>(
                CreateLocation(tok, import_chain_.back()), true);
        case TokenType::NULL_LIT:
            return std::make_shared<jstlang::NullNode>(
                CreateLocation(tok, import_chain_.back()));
        case TokenType::IDENTIFIER:
            return std::make_shared<jstlang::CallNode>(
                CreateLocation(tok, import_chain_.back()), tok.value);

        default:
            return nullptr;
    }
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] auto NativeParser::ParseInfix(ASTNodePtr const& prev_node,
                                            Token const& curr_token,
                                            unsigned max_priority)
    -> ASTNodePtr {
    auto lhs = prev_node;
    auto next = curr_token;
    while (true) {
        auto begin = next;
        bool negate{};
        bool minus{};
        BinaryOp bop = BinaryOp::Plus;
        unsigned op_priority = 0;

        // in order to deal with situation:
        //      local foo = 'foo';
        //      local bar() = 'bar';
        //      foo + bar()
        // that no token left after bar() and we don't have {}.
        if (tokens_.Size() < 2) {
            return lhs;
        }

        switch (tokens_.Peek().type) {
            // Logical / arithmetic binary operator.
            case TokenType::IN:
            case TokenType::OPERATOR: {
                // These occur if the outer statement was an assert or array
                // slice. Either way, we terminate the parsing here.
                if (tokens_.Peek().value == ":" ||
                    tokens_.Peek().value == "::") {
                    return lhs;
                }
                auto found_bop = OpIsBinary(tokens_.Peek().value);
                if (not found_bop) {
                    std::ostringstream strs;
                    strs << "not a binary operator: " << tokens_.Peek().value;
                    throw ParserException(strs.str());
                }
                bop = *found_bop;
                op_priority = kPrecedenceMap.at(*found_bop);
            } break;

            // Index, Apply
            case TokenType::DOT:
            case TokenType::BRACKET_L:
            case TokenType::PAREN_L:
            case TokenType::BRACE_L:
                op_priority = kApplyPriority;
                break;

            default:
                // This happens when we reach EOF or the terminating token of an
                // outer context.
                return lhs;
        }
        if (bop == BinaryOp::Equal && tokens_.Peek().value == "!=") {
            negate = true;
        }
        if (bop == BinaryOp::Plus && tokens_.Peek().value == "-") {
            minus = true;
        }

        // If higher precedence than the outer recursive call, let outer handle;
        // eg: 1 + 2 * 3, when parseInfix(2, "*", 3), it returns 2 so that "*"
        // won't be consumed, let outer "+"" decide.
        if (op_priority >= max_priority) {
            return lhs;
        }

        next = tokens_.Pop();
        switch (next.type) {
            case TokenType::BRACKET_L: {
                ASTNodePtr target = nullptr;
                if (tokens_.Peek().type == TokenType::BRACE_R) {
                    throw ParserException(
                        "unexpected bracket_r when parsing index");
                }

                if (tokens_.Peek().value != ":" &&
                    tokens_.Peek().value != "::") {
                    target = Parse(kMaxPriority);
                }

                if ((tokens_.Peek().type == TokenType::OPERATOR &&
                     tokens_.Peek().value == "::") ||
                    tokens_.Peek().type != TokenType::BRACKET_R) {
                    throw ParserException("does not support slice");
                }
                tokens_.PopCheck(TokenType::BRACKET_R);  // end token check
                lhs = std::make_shared<jstlang::LookupNode>(
                    CreateLocation(begin, tokens_.Peek(), import_chain_.back()),
                    target,
                    lhs);
                break;
            }
            case TokenType::DOT: {
                Token const field_id = tokens_.PopCheck(TokenType::IDENTIFIER);
                auto target = std::make_shared<jstlang::StringNode>(
                    CreateLocation(field_id, import_chain_.back()),
                    field_id.value);

                lhs = std::make_shared<jstlang::LookupNode>(
                    CreateLocation(begin, field_id, import_chain_.back()),
                    std::move(target),
                    lhs);

                break;
            }
            case TokenType::PAREN_L: {
                auto params = ParseCallArgs();
                if (tokens_.Size() >= 2) {
                    tokens_.PopCheck(TokenType::PAREN_R);
                }
                bool got_named = false;
                for (const auto& arg : params) {
                    if (arg.first.has_value()) {
                        got_named = true;
                    }
                    else {
                        if (got_named) {
                            throw ParserException(
                                "Positional argument after a named argument is "
                                "not allowed",
                                CreateLocation(tokens_.Peek(),
                                               import_chain_.back()));
                        }
                    }
                }

                // a variable read (call without arguments) becomes a call of
                // the variable; the result of a call is called as expression
                if (auto derived =
                        jstlang::ASTNode::CastPtr<jstlang::CallNode>(lhs);
                    derived and derived->IsVarRead()) {
                    lhs = std::make_shared<jstlang::CallNode>(
                        CreateLocation(
                            begin, tokens_.Peek(), import_chain_.back()),
                        derived->GetTarget(),
                        std::move(params));
                }
                else {
                    lhs = std::make_shared<jstlang::CallNode>(
                        CreateLocation(
                            begin, tokens_.Peek(), import_chain_.back()),
                        lhs,
                        std::move(params));
                }
                break;
            }
            case TokenType::IN:
            case TokenType::OPERATOR: {
                auto const rhs = Parse(op_priority);
                auto const loc =
                    CreateLocation(begin, rhs, import_chain_.back());
                lhs = MakeOperationNode(loc, lhs, rhs, bop, negate, minus);
                break;
            }

            default:
                throw ParserException(
                    "should not be here",
                    CreateLocation(next, import_chain_.back()));
                return nullptr;
        }
    }
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] auto NativeParser::ParseContent(const Token& begin)
    -> ASTNodePtr {
    auto fields = jstlang::MapNode::fields_t{};
    // a field should followed by a comma,
    // a comma should followed by a filed
    enum class FieldState : std::uint8_t {
        FIRST_FIELD,
        EXPECTING_FIELD_OR_CLOSE,
        EXPECTING_COMMA_OR_CLOSE
    };
    // local set to track seen identifiers
    std::unordered_set<std::string> seen_identifier;
    // map has unique fields at construction. This is the default unless a
    // computed field is detected while parsing all fields (e.g., ['foo'+'bar'])
    auto has_unique_fields = jstlang::MapNode::Unique::Yes;
    FieldState field_state = FieldState::FIRST_FIELD;
    Token tok = begin;

    auto make_map_node = [&](const Token& tok) {
        return std::make_shared<jstlang::MapNode>(
            CreateLocation(tok, import_chain_.back()),
            std::move(fields),
            has_unique_fields);
    };

    auto parse_fields = [this,
                         &seen_identifier,
                         &has_unique_fields,
                         &tok,
                         &begin,
                         &fields,
                         &field_state]() -> void {
        switch (tok.type) {
            case TokenType::BRACKET_L:
            case TokenType::IDENTIFIER:
            case TokenType::STRING_SINGLE:
            case TokenType::STRING_DOUBLE:
            case TokenType::REF_STRING:
            case TokenType::VAR_STRING:
            case TokenType::TEXT_BLOCK: {
                std::shared_ptr<ASTNode> lhs = nullptr;
                Location const loc =
                    CreateLocation(begin, tok, import_chain_.back());
                // detecting duplicate identifier A, 'A-B'.

                if (tok.type == TokenType::IDENTIFIER ||
                    tok.type == TokenType::STRING_SINGLE ||
                    tok.type == TokenType::STRING_DOUBLE ||
                    tok.type == TokenType::TEXT_BLOCK) {
                    lhs = std::make_shared<jstlang::StringNode>(loc, tok.value);
                    if (!seen_identifier.insert(tok.value).second) {
                        throw ParserException("Duplicate identifier found",
                                              loc);
                    }
                    tokens_.Advance();  // skip lhs
                }
                else if (tok.type == TokenType::REF_STRING) {
                    lhs = std::make_shared<jstlang::RefNode>(
                        loc,
                        jstlang::DecodeRefString(tok.value,
                                                 jstlang::RefContext::Target,
                                                 jstlang::RefSyntax::Legacy));
                    tokens_.Advance();  // skip lhs
                }
                else if (tok.type == TokenType::VAR_STRING) {
                    lhs = std::make_shared<jstlang::VarNode>(loc, tok.value);
                    tokens_.Advance();  // skip lhs
                }
                else {
                    // it's bracket_L operation, expecting bracket_r after lhs
                    tokens_.Advance();
                    lhs = Parse(kMaxPriority);
                    tokens_.PopCheck(TokenType::BRACKET_R);
                    if (ASTNode::Cast<jstlang::StringNode const*>(lhs.get()) !=
                        nullptr) {
                        // this is a computed field, so uniqueness at the time
                        // of the map's construction is not guaranteed anymore
                        has_unique_fields = jstlang::MapNode::Unique::Maybe;
                    }
                }
                jstlang::FuncNode::params_t params;
                bool is_func{};
                if (tokens_.Peek().type == TokenType::PAREN_L) {
                    tokens_.Advance();  // pop paren_l
                    params = ParseFuncArgs();
                    is_func = true;
                    tokens_.PopCheck(TokenType::PAREN_R);
                }
                tok = tokens_.PopCheck(TokenType::OPERATOR);
                if (tok.value != ":") {
                    throw ParserException(
                        "Expecting a colon after lhs.",
                        CreateLocation(tok, import_chain_.back()));
                }
                ASTNodePtr rhs = Parse(kMaxPriority);
                if (is_func) {
                    rhs = std::make_shared<FuncNode>(loc, params, rhs);
                }
                tok = tokens_.Peek();  // update tok position after rhs
                auto entry = jstlang::MapNode::entry_t{lhs, rhs};
                fields.emplace_back(entry);
                field_state = FieldState::EXPECTING_COMMA_OR_CLOSE;
            } break;

            default:
                throw Unexpected(
                    tok, "parsing field definition", import_chain_.back());
        }
    };

    while (true) {
        tok = tokens_.Peek();
        if (tok.type == TokenType::BRACE_R) {
            if (tokens_.Size() > 1) {
                tokens_.Advance();
            }
            return make_map_node(tok);
        }

        if (tok.type == TokenType::FOR) {
            // It's a for comprehension
            tok = tokens_.Pop();
            Token id_tok = tokens_.PopCheck(TokenType::IDENTIFIER);
            tokens_.PopCheck(TokenType::IN);
            ASTNodePtr range = Parse(kMaxPriority);
            tokens_.PopCheck(TokenType::BRACE_R);
            auto loc = CreateLocation(tok, range, import_chain_.back());
            auto make_map = std::make_shared<jstlang::MapNode>(
                loc, std::move(fields), has_unique_fields);
            auto foreach =
                std::make_shared<jstlang::ForEachNode>(loc,
                                                       std::move(id_tok.value),
                                                       std::move(range),
                                                       std::move(make_map));
            static auto const kUnionBuiltin =
                std::make_shared<jstlang::BuiltinNode>("union");
            return std::make_shared<jstlang::CallNode>(
                loc,
                kUnionBuiltin,
                jstlang::CallNode::params_t{{"maps", std::move(foreach)}});
        }

        if (field_state == FieldState::EXPECTING_COMMA_OR_CLOSE) {
            throw ParserException("expected a comma before next field.",
                                  CreateLocation(tok, import_chain_.back()));
        }

        parse_fields();
        field_state = (tok.type == TokenType::COMMA)
                          ? FieldState::EXPECTING_FIELD_OR_CLOSE
                          : field_state;

        if (field_state == FieldState::EXPECTING_FIELD_OR_CLOSE) {
            tokens_.Advance();  // pop out the comma in between fields
        }
    }
}

[[nodiscard]] auto NativeParser::ParseLocalImport() -> ASTNodePtr {  // NOLINT
    std::unique_ptr<Token> const begin_ptr(new Token(tokens_.Peek()));
    const Token& begin = *begin_ptr;
    std::unordered_set<std::string>
        seen_identifier;  // Local set to track seen identifiers
    switch (begin.type) {
        case TokenType::LOCAL: {
            tokens_.Advance();  // pop keyword: local
            const Token idf = tokens_.PopCheck(TokenType::IDENTIFIER);
            if (!seen_identifier.insert(idf.value).second) {
                throw ParserException(
                    "Duplicate identifier found",
                    CreateLocation(idf, import_chain_.back()));
            }

            ASTNodePtr body;
            jstlang::FuncNode::params_t params;
            bool const is_function = tokens_.Peek().type == TokenType::PAREN_L;

            if (is_function) {
                tokens_.Advance();  // skip "("
                params = ParseFuncArgs();
                tokens_.Advance();  // skip ")"
                tokens_.PopCheck(TokenType::OPERATOR, "=");
                body = Parse(kMaxPriority);
                tokens_.PopCheck(TokenType::SEMICOLON);  // close the funcnode
            }
            else if (tokens_.Peek().type == TokenType::OPERATOR &&
                     tokens_.Peek().value == "=") {
                tokens_.Advance();  // skip "="
                body = Parse(kMaxPriority);
                // advance();  //   skip "}"
                tokens_.PopCheck(TokenType::SEMICOLON);
            }
            else {
                throw ParserException(
                    "Expecting PAREN_L or = but got",
                    CreateLocation(tokens_.Peek(), import_chain_.back()));
            }
            auto loc = CreateLocation(begin, body, import_chain_.back());
            auto next = Parse(kMaxPriority);
            ASTNodePtr value =
                is_function ? std::make_shared<FuncNode>(loc, params, body)
                            : body;
            return std::make_shared<jstlang::LetNode>(
                loc, idf.value, std::move(value), std::move(next));
        }

        case TokenType::IMPORT: {
            tokens_.Advance();  // skip import
            auto tok = tokens_.Pop();
            auto file = std::string{};
            auto repo = std::optional<std::string>{};
            switch (tok.type) {
                case TokenType::STRING_SINGLE:
                case TokenType::STRING_DOUBLE:
                    if (tok.value.starts_with("@")) {
                        // file-reference to another repository:
                        // '@<repo>//<file>'
                        auto const& data = DecodeRefString(
                            tok.value, jstlang::RefContext::File);
                        file = data.module;
                        repo = data.repo;
                    }
                    else if (tok.value.starts_with("//")) {
                        // relative to the root of the current repository
                        file = tok.value.substr(1);
                    }
                    else {
                        // relative to the current file (or, as legacy, an
                        // absolute path '/<file>' relative to the root)
                        file = tok.value;
                    }
                    break;
                case TokenType::REF_STRING: {
                    // legacy file-reference to another repository:
                    // @'<repo>//<file>'
                    auto const& data =
                        DecodeRefString(tok.value,
                                        jstlang::RefContext::File,
                                        jstlang::RefSyntax::Legacy);
                    if (data.type != jstlang::RefType::Ext) {
                        throw ParserException{
                            "Missing repository for import from external "
                            "file-reference @'<repo>//<file_path>'.",
                            CreateLocation(tok, import_chain_.back())};
                    }
                    file = data.module;
                    repo = data.repo;
                } break;
                default: {
                    throw ParserException{
                        "Only imports from plain paths or ref-strings are "
                        "supported.",
                        CreateLocation(tok, import_chain_.back())};
                } break;
            }

            auto location = ResolveImport(
                repo, file, CreateLocation(tok, import_chain_.back()));
            auto loc =
                CreateLocation(begin, tokens_.Peek(), import_chain_.back());
            if (defer_imports_) {
                // unresolved, resolved during evaluation by the location of
                // the imported file
                return std::make_shared<jstlang::ForeignNode>(
                    loc,
                    std::make_shared<FileLocation const>(std::move(location)));
            }

            auto import_parser = std::make_unique<NativeParser>(
                context_, reader_, import_chain_, false, repos_);
            return std::make_shared<jstlang::ForeignNode>(
                loc, import_parser->ParseFile(location));
        }

        case TokenType::FUNCTION: {
            tokens_.Advance();
            auto next = tokens_.Pop();
            if (next.type == TokenType::PAREN_L) {
                auto params = ParseFuncArgs();
                tokens_.Advance();  // skip ")"
                ASTNodePtr const body = Parse(kMaxPriority);
                return std::make_shared<jstlang::FuncNode>(
                    CreateLocation(begin, body, import_chain_.back()),
                    std::move(params),
                    body);
            }
            throw ParserException("Expecting a PAREN_L instead.",
                                  CreateLocation(next, import_chain_.back()));
        }

        case TokenType::IF: {
            tokens_.Advance();
            ASTNodePtr cond = Parse(kMaxPriority);
            tokens_.PopCheck(TokenType::THEN);
            ASTNodePtr branch_true = Parse(kMaxPriority);
            if (tokens_.Peek().type == TokenType::ELSE) {
                tokens_.Advance();  // pop else
                ASTNodePtr branch_false = Parse(kMaxPriority);
                return std::make_shared<jstlang::IfNode>(
                    CreateLocation(begin, branch_false, import_chain_.back()),
                    std::move(cond),
                    std::move(branch_true),
                    std::move(branch_false));
            }
            return std::make_shared<jstlang::IfNode>(
                CreateLocation(begin, branch_true, import_chain_.back()),
                std::move(cond),
                std::move(branch_true),
                ASTNodePtr{});
        }

        default:
            return nullptr;
    }
}

// Parse a comma-separated list of expressions.
template <class TParams>
    requires(std::same_as<TParams, FuncNode::params_t> ||
             std::same_as<TParams, CallNode::params_t>)
[[nodiscard]] auto NativeParser::ParseArgs() -> TParams {
    TParams params{};

    bool got_comma = false;
    bool first = true;
    while (true) {
        Token const next = tokens_.Peek();
        if (next.type == TokenType::PAREN_R) {
            return params;
        }
        if (!first && !got_comma) {
            throw ParserException("expect a comma before next field",
                                  CreateLocation(next, import_chain_.back()));
        }

        auto name = std::optional<std::string>{};
        auto temp_name = std::string{};
        ASTNodePtr expr = nullptr;
        bool complex_arg = false;
        if (next.type == TokenType::IDENTIFIER ||
            next.type == TokenType::STRING_SINGLE ||
            next.type == TokenType::STRING_DOUBLE) {
            Token const maybe_eq = tokens_.PeekNext();
            temp_name = tokens_.Peek().value;
            if (maybe_eq.type == TokenType::OPERATOR && maybe_eq.value == "=") {
                name = tokens_.Peek().value;
                tokens_.Advance();  // id
                tokens_.Advance();  // eq
                complex_arg = true;
            }
        }

        expr = Parse(kMaxPriority);
        got_comma = false;
        first = false;
        if (tokens_.Peek().type == TokenType::COMMA) {
            got_comma = true;
            tokens_.Advance();
        }

        if constexpr (std::is_same_v<TParams, FuncNode::params_t>) {
            if (complex_arg) {
                // with default arguments
                params.emplace_back(std::move(*name), std::move(expr));
            }
            else {
                params.emplace_back(std::move(temp_name), ASTNodePtr{});
            }
        }
        else {
            params.emplace_back(std::move(name), std::move(expr));
        }
    }
}

[[nodiscard]] auto NativeParser::ParseFuncArgs() -> FuncNode::params_t {
    return ParseArgs<FuncNode::params_t>();
}

[[nodiscard]] auto NativeParser::ParseCallArgs() -> CallNode::params_t {
    return ParseArgs<CallNode::params_t>();
}

// use NativeParser as ParserImpl
class ParserImpl : public NativeParser {
    using NativeParser::NativeParser;
};

Parser::Parser(gsl::not_null<ASTContext*> const& context,
               FileReader reader,
               bool defer_imports,
               RepoResolver repos)
    : impl_{std::make_unique<ParserImpl>(context,
                                         std::move(reader),
                                         std::vector<SourceFile const*>{},
                                         defer_imports,
                                         std::move(repos))} {}

Parser::~Parser() = default;

auto Parser::ParseFile(FileLocation const& location) -> ASTNodePtr {
    return impl_->ParseFile(location);
}

auto Parser::ParseData(FileLocation location,
                       std::string content) -> ASTNodePtr {
    return impl_->ParseData(std::move(location), std::move(content));
}

namespace {

void CollectImports(ASTNodePtr const& node,
                    std::vector<FileLocation>* imports) {
    if (auto const* foreign = ASTNode::Cast<ForeignNode const*>(node.get())) {
        if (foreign->GetImport()) {
            imports->emplace_back(*foreign->GetImport());
        }
        return;  // resolved imports are processed already
    }
    ForEachChild(*node, [imports](ASTNodePtr const& child) {
        CollectImports(child, imports);
    });
}

}  // namespace

auto CollectImports(ASTNodePtr const& ast) -> std::vector<FileLocation> {
    auto imports = std::vector<FileLocation>{};
    CollectImports(ast, &imports);
    return imports;
}

}  // namespace jstlang
