#include "language.hpp"
#include <charconv>
#include <limits>
namespace oui {
bool builtin(View name) {
  for (auto s :
       {"Count", "First",       "Last",    "Sum", "Avg",   "Min",   "Max",
        "Sort",  "Filter",      "Round",   "Abs", "Floor", "Ceil",  "Each",
        "Run",   "ToAssistant", "OpenUrl", "Set", "Reset", "Action"})
    if (name == s)
      return true;
  return false;
}
namespace {
bool alpha(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
bool digit(char c) { return c >= '0' && c <= '9'; }
bool word(char c) { return alpha(c) || digit(c); }
bool startsStatement(View s) {
  s = trim(s);
  if (s.starts_with('$'))
    s.remove_prefix(1);
  if (s.empty() || !alpha(s.front()))
    return false;
  while (!s.empty() && word(s.front()))
    s.remove_prefix(1);
  s = trim(s);
  return s.starts_with('=') && !s.starts_with("==");
}
string fences(View s) {
  if (s.find("\x60\x60\x60") == View::npos)
    return string(s);
  string inside, outside;
  bool block = false, script = false, quoted = false, program = false,
       bare = false, first = true;
  int depth = 0;
  while (true) {
    auto e = s.find('\n');
    auto line = s.substr(0, e), t = trim(line);
    if (!quoted && t.starts_with("\x60\x60\x60")) {
      depth = 0;
      if (block) {
        block = false;
        script = false;
      } else {
        t = trim(t.substr(3));
        size_t i = 0;
        while (i < t.size() &&
               (word(t[i]) || t[i] == '+' || t[i] == '.' || t[i] == '-'))
          ++i;
        auto rest = trim(t.substr(i));
        if (rest.find("\x60\x60\x60") == View::npos) {
          block = true;
          first = true;
          script = t.substr(0, i) == "openui-js";
          if (startsStatement(rest))
            t = rest;
          if (startsStatement(t) && !script) {
            inside += t;
            inside += '\n';
            first = false;
            program = true;
          }
        }
      }
    } else if (!script) {
      auto &buf = block ? inside : outside;
      buf += line;
      buf += '\n';
      bool stmt = startsStatement(line);
      if (!block)
        bare |= stmt;
      if (block && first && !t.empty() && !t.starts_with('#') &&
          !t.starts_with("//")) {
        program |= stmt;
        first = false;
      }
      if (quoted || depth || block || stmt)
        for (size_t i = 0; i < line.size(); ++i) {
          char c = line[i];
          if (quoted && c == '\\')
            ++i;
          else if (c == '"')
            quoted = !quoted;
          else if (!quoted && View("([{").find(c) != View::npos)
            ++depth;
          else if (!quoted && depth && View(")]}").find(c) != View::npos)
            --depth;
        }
    }
    if (e == View::npos)
      break;
    s.remove_prefix(e + 1);
  }
  return program || (!bare && !trim(inside).empty()) ? inside : outside;
}
string clean(View s) {
  string out;
  out.reserve(s.size());
  char quote = 0;
  for (size_t i = 0; i < s.size(); ++i) {
    char c = s[i];
    if (quote) {
      out += c;
      if (c == quote)
        quote = 0;
      else if (c == '\\' && i + 1 < s.size())
        out += s[++i];
      continue;
    }
    if (c == '#' || (c == '/' && s.substr(i, 2) == "//")) {
      while (!out.empty() &&
             (out.back() == ' ' || out.back() == '\t' || out.back() == '\r'))
        out.pop_back();
      i = s.find('\n', i);
      if (i == View::npos)
        break;
      c = '\n';
    }
    if (c == '"' || c == '\'')
      quote = c;
    out += c;
  }
  return out;
}
struct Token {
  enum Kind { Punct, Id, Type, Dollar, At, Literal } kind;
  string text;
  V value;
};
// The lexer can emit a partially streamed exponent. JS keeps the token
// numeric even when its value is NaN or outside the finite double range.
double literalNumber(View token) {
  double value = 0;
  auto end = token.data() + token.size();
  auto parsed = std::from_chars(token.data(), end, value);
  if (parsed.ptr != end || parsed.ec == std::errc::invalid_argument)
    return std::numeric_limits<double>::quiet_NaN();
  if (parsed.ec != std::errc::result_out_of_range)
    return value;

  // from_chars reports both underflow and overflow with the same code.
  // Compare the first nonzero digit to the shifted decimal point. The
  // exponent sign alone is ambiguous for a long significand.
  bool negative = token.starts_with('-');
  if (negative)
    token.remove_prefix(1);
  auto e = token.find_first_of("eE");
  auto digits = token.substr(0, e);
  auto first = digits.find_first_of("123456789");
  auto point = digits.find('.');
  if (point == View::npos)
    point = digits.size();
  double exponent = 0;
  if (e != View::npos) {
    auto exp = token.substr(e + 1);
    if (exp.starts_with('+'))
      exp.remove_prefix(1);
    auto r = std::from_chars(exp.data(), end, exponent);
    if (r.ec == std::errc::result_out_of_range)
      exponent = exp.starts_with('-') ? -std::numeric_limits<double>::infinity()
                                      : std::numeric_limits<double>::infinity();
  }
  bool overflow =
      first != View::npos && double(point) + exponent > double(first);
  value = overflow ? std::numeric_limits<double>::infinity() : 0.0;
  return negative ? -value : value;
}
vector<Token> lex(View s) {
  vector<Token> ts;
  for (size_t i = 0; i < s.size();) {
    size_t start = i;
    char c = s[i++], next = i < s.size() ? s[i] : 0;
    if (c == '"' || c == '\'') {
      string v;
      while (i < s.size()) {
        char ch = s[i++];
        if (ch == c)
          break;
        if (ch == '\\' && i < s.size()) {
          ch = s[i++];
          if (ch == 'n')
            ch = '\n';
          else if (ch == 't')
            ch = '\t';
        }
        if (c == '\'')
          v += ch;
      }
      if (c == '"') {
        auto raw = s.substr(start, i - start);
        V parsed = parseJson(raw);
        v = parsed.nil() ? string(raw.substr(1, raw.size() - 2))
                         : std::move(parsed.str);
      }
      ts.push_back({Token::Literal, {}, std::move(v)});
      continue;
    }
    if (alpha(c) || ((c == '$' || c == '@') && alpha(next))) {
      while (i < s.size() && word(s[i]))
        ++i;
      string id(s.substr(start + (c == '@'), i - start - (c == '@')));
      if (c != '@' && (id == "true" || id == "false" || id == "null"))
        ts.push_back({Token::Literal, {}, parseJson(id)});
      else
        ts.push_back({c == '@'               ? Token::At
                      : c == '$'             ? Token::Dollar
                      : c >= 'A' && c <= 'Z' ? Token::Type
                                             : Token::Id,
                      id,
                      {}});
      continue;
    }
    bool after =
        !ts.empty() && (ts.back().kind != Token::Punct ||
                        ts.back().text == ")" || ts.back().text == "]");
    if (digit(c) || (c == '-' && !after && digit(next))) {
      while (i < s.size() && digit(s[i]))
        ++i;
      if (i + 1 < s.size() && s[i] == '.' && digit(s[i + 1])) {
        ++i;
        while (i < s.size() && digit(s[i]))
          ++i;
      }
      if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < s.size() && (s[i] == '+' || s[i] == '-'))
          ++i;
        while (i < s.size() && digit(s[i]))
          ++i;
      }
      ts.push_back(
          {Token::Literal, {}, literalNumber(s.substr(start, i - start))});
      continue;
    }
    if (View("()[]{}:,=<>!?&|.-+*/%").find(c) == View::npos)
      continue;
    string p(1, c);
    if (c == '&' || c == '|') {
      p += c;
      if (next == c)
        ++i;
    } else if (next == '=' && View("=<>!").find(c) != View::npos) {
      p += '=';
      ++i;
    }
    ts.push_back({Token::Punct, p, {}});
  }
  return ts;
}
int precedence(View p) {
  if (p == "?")
    return 1;
  if (p == "||")
    return 2;
  if (p == "&&")
    return 3;
  if (p == "==" || p == "!=")
    return 4;
  if (p == ">" || p == "<" || p == ">=" || p == "<=")
    return 5;
  if (p == "+" || p == "-")
    return 6;
  if (p == "*" || p == "/" || p == "%")
    return 7;
  if (p == "." || p == "[")
    return 9;
  return 0;
}
struct ExpressionParser {
  vector<Token> tokens;
  size_t pos = 2;
  bool depthExceeded = false;
  bool overLimit(int depth) {
    if (depth <= 96)
      return false;
    depthExceeded = true;
    pos = tokens.size();
    return true;
  }
  View peek() const {
    return pos < tokens.size() ? View(tokens[pos].text) : View{};
  }
  bool take(View p) {
    if (peek() != p)
      return false;
    ++pos;
    return true;
  }
  string key() {
    if (pos >= tokens.size())
      return "?";
    auto &t = tokens[pos++];
    if (t.kind == Token::Dollar)
      return t.text.substr(1);
    if (t.kind == Token::Type || t.kind == Token::Id)
      return t.text;
    return t.value.kind == V::String || t.value.kind == V::Number
               ? t.value.text()
               : "?";
  }
  Expr parse(int minPrec = 0, int depth = 0) {
    if (pos >= tokens.size() || overLimit(depth))
      return Expr();
    auto &t = tokens[pos++];
    Expr x;
    if (t.kind == Token::Literal)
      x.value = t.value;
    else if (t.kind == Token::Dollar) {
      x = Expr(Expr::State, t.text);
      if (take("=")) {
        x.kind = Expr::Assign;
        x.args.push_back(parse(0, depth + 1));
      }
    } else if (t.text == "!" || t.text == "-") {
      x = Expr(Expr::Operator, t.text);
      x.args.push_back(parse(8, depth + 1));
    } else if (t.text == "(") {
      x = parse(0, depth + 1);
      take(")");
    } else if (t.text == "[" || t.text == "{" ||
               ((t.kind == Token::At ||
                 (t.kind == Token::Type &&
                  (!builtin(t.text) || t.text == "Action"))) &&
                take("("))) {
      x = Expr(t.text == "["                             ? Expr::List
               : t.text == "{"                           ? Expr::Record
               : t.kind == Token::At && !builtin(t.text) ? Expr::Function
                                                         : Expr::Call,
               t.text);
      View close = x.kind == Expr::List     ? "]"
                   : x.kind == Expr::Record ? "}"
                                            : ")";
      while (pos < tokens.size() && !take(close)) {
        if (x.kind == Expr::Record) {
          x.keys.push_back(key());
          take(":");
        }
        x.args.push_back(parse(0, depth + 1));
        take(",");
      }
    } else if (t.kind != Token::Punct)
      x = Expr(Expr::Ref, t.text);
    while (precedence(peek()) > minPrec) {
      if (overLimit(++depth))
        break;
      auto op = tokens[pos++].text;
      Expr next(Expr::Operator, op);
      next.args.push_back(std::move(x));
      if (op == ".") {
        Expr field;
        field.value = key();
        next.args.push_back(std::move(field));
      } else if (op == "?") {
        next.args.push_back(parse(0, depth));
        take(":");
        next.args.push_back(parse(0, depth));
      } else if (op == "[") {
        next.args.push_back(parse(0, depth));
        take("]");
      } else
        next.args.push_back(parse(precedence(op), depth));
      x = std::move(next);
    }
    return x;
  }
};
Stmt statement(View line) {
  ExpressionParser p{lex(line)};
  if (p.tokens.size() < 3 || p.tokens[1].text != "=")
    return {};
  auto &t = p.tokens[0];
  if (t.kind != Token::Id && t.kind != Token::Type && t.kind != Token::Dollar)
    return {};
  auto expr = p.parse();
  // Discard the partial expression to avoid executing a truncated action.
  if (p.depthExceeded)
    expr = Expr();
  return std::make_shared<Statement>(
      Statement{t.text, string(line), std::move(expr), p.depthExceeded});
}
} // namespace
void Program::put(Stmt s) {
  auto &prev = symbols[s->id];
  if (prev)
    *std::find(order.begin(), order.end(), prev) = s;
  else
    order.push_back(s);
  prev = s;
}
Program Parser::parse(View text, bool end) {
  string buffer = clean(fences(trim(text)));
  auto s = trim(buffer);
  // A late fence can change the entire source. Otherwise reuse complete
  // statements.
  if (!s.starts_with(prefix)) {
    completed = {};
    prefix.clear();
  }
  size_t start = prefix.size();
  string close;
  char quote = 0;
  bool escape = false;
  int ternary = 0;
  for (size_t i = start; i < s.size(); ++i) {
    char c = s[i];
    if (escape) {
      escape = false;
      continue;
    }
    if (quote) {
      if (c == '\\')
        escape = true;
      else if (c == quote)
        quote = 0;
      continue;
    }
    if (c == '"' || c == '\'')
      quote = c;
    else if (c == '(' || c == '[' || c == '{')
      close += c == '(' ? ')' : c == '[' ? ']' : '}';
    else if (!close.empty() && c == close.back())
      close.pop_back();
    else if (close.empty()) {
      if (c == '?')
        ++ternary;
      if (c == ':' && ternary)
        --ternary;
      if (c == '\n' && !ternary) {
        size_t next = s.find_first_not_of(" \r\t\n", i + 1);
        if (next != View::npos && s[next] == '?')
          continue;
        if (auto stmt = statement(trim(s.substr(start, i - start))))
          completed.put(stmt);
        start = i + 1;
      }
    }
  }
  prefix = s.substr(0, start);
  Program program = completed;
  program.incomplete = s.empty() || quote || !close.empty();
  string tail(trim(s.substr(start)));
  if (!end && !tail.empty() && text.ends_with(tail)) {
    auto dollar = tail.rfind('$');
    if (dollar != string::npos && dollar + 1 < tail.size() &&
        std::all_of(tail.begin() + dollar + 1, tail.end(), word)) {
      string var = tail.substr(dollar);
      size_t pos = 0;
      while ((pos = tail.find(var, pos)) < dollar &&
             word(tail[pos + var.size()]))
        ++pos;
      if (pos == dollar)
        program.partialState = var;
    }
  }
  if (escape)
    tail += '\\';
  if (quote)
    tail += quote;
  tail.append(close.rbegin(), close.rend());
  if (auto stmt = statement(tail); stmt && (!program.incomplete || end ||
                                            !program.symbols.count(stmt->id))) {
    program.pending = stmt;
    program.put(stmt);
  }
  return program;
}
static void collect(const Expr &e, vector<string> &refs) {
  if (e.kind == Expr::Ref)
    refs.push_back(e.name);
  for (auto &child : e.args)
    collect(child, refs);
}
string merge(View current, View patch) {
  Program p = Parser{}.parse(current, true), q = Parser{}.parse(patch, true);
  if (q.order.empty())
    return string(current);
  bool initial = p.order.empty();
  for (auto &stmt : q.order) {
    if (!initial && !stmt->depthExceeded && stmt->expr.kind == Expr::Literal &&
        stmt->expr.value.nil()) {
      auto &prev = p.symbols[stmt->id];
      std::erase(p.order, prev);
      p.symbols.erase(stmt->id);
    } else
      p.put(stmt);
  }
  bool gc = !initial && p.symbols.count("root");
  std::set<string> keep;
  vector<string> refs{"root"};
  while (!refs.empty()) {
    auto id = refs.back();
    refs.pop_back();
    if (keep.insert(id).second && p.symbols.count(id))
      collect(p.symbols[id]->expr, refs);
  }
  string out;
  for (auto &stmt : p.order)
    if (!gc || keep.count(stmt->id) || stmt->id.starts_with('$')) {
      if (!out.empty())
        out += '\n';
      out += stmt->raw;
    }
  return out;
}
} // namespace oui
