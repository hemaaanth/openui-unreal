#pragma once
#include <map>
#include <memory>
#include <openui/json.hpp>
#include <openui/openui.h>
#include <set>

namespace oui {
// The normal JSON representation maps non-finite numbers to null.
const V &snapshotValue(oui_session *);
struct Expr {
  enum Kind {
    Literal,
    Ref,
    State,
    Assign,
    List,
    Record,
    Call,
    Function,
    Operator
  } kind = Literal;
  string name;
  V value;
  vector<Expr> args;
  vector<string> keys;
  explicit Expr(Kind k = Literal, string n = {})
      : kind(k), name(std::move(n)) {}
  bool reserved() const {
    return kind == Call && (name == "Query" || name == "Mutation");
  }
};
bool builtin(View name);
size_t utf16Length(View);
V operation(View, const V &, const V &);
V function(View, const V &);
struct Statement {
  string id, raw;
  Expr expr;
  bool depthExceeded = false;
  bool state() const { return id.starts_with('$') && !expr.reserved(); }
};
using Stmt = std::shared_ptr<const Statement>;
struct Program {
  vector<Stmt> order;
  std::map<string, Stmt> symbols;
  bool incomplete = false;
  string partialState;
  Stmt pending;
  void put(Stmt s);
};
struct Parser {
  Program completed;
  string prefix;
  Program parse(View text, bool end);
};
string merge(View current, View patch);
V evaluate(const Program &, const V &library, const V &edits, const V &results,
           V &requests);
bool validate(const V &rules, const V &value);
} // namespace oui
