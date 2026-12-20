#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>
#include <utility>
#include <initializer_list>
namespace oui {
using std::string;
using std::vector;
using View = std::string_view;
View trim(View s);
string number(double n);
struct Value {
  enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
  double num = 0;
  string str;
  vector<string> keys;
  vector<Value> items;
  // Runtime tags cannot be supplied by untrusted data.
  bool dynamic = false, element = false, plan = false, binding = false;
  Value() = default;
  Value(bool b) : kind(Bool), num(b) {}
  Value(double n) : kind(Number), num(n) {}
  Value(string s) : kind(String), str(std::move(s)) {}
  Value(const char *s) : Value(string(s)) {}
  static Value array(vector<Value> v = {}) {
    Value a;
    a.kind = Array;
    a.items = std::move(v);
    return a;
  }
  static Value
  object(std::initializer_list<std::pair<string, Value>> fields = {}) {
    Value o;
    o.kind = Object;
    for (auto &[k, v] : fields)
      o.set(k, v);
    return o;
  }
  bool nil() const { return kind == Null; }
  bool truth() const {
    return kind == String ? !str.empty()
                          : kind == Array || kind == Object || (num != 0 && !std::isnan(num));
  }
  bool is(View s) const { return kind == String && str == s; }
  size_t find(View k) const {
    return std::find(keys.begin(), keys.end(), k) - keys.begin();
  }
  bool has(View k) const { return find(k) < keys.size(); }
  const Value &at(size_t i) const {
    static const Value empty;
    return i < items.size() ? items[i] : empty;
  }
  const Value &operator[](View k) const { return at(find(k)); }
  void set(const string &k, Value v) {
    auto i = find(k);
    if (i == keys.size()) {
      keys.push_back(k);
      items.push_back(std::move(v));
    } else
      items[i] = std::move(v);
  }
  void add(Value v) { items.push_back(std::move(v)); }
  bool contains(const Value &v) const {
    return std::find(items.begin(), items.end(), v) != items.end();
  }
  bool operator==(const Value &other) const;
  string json() const;
  string text() const;
  double numeric(double fallback = 0) const;
};
using V = Value;
inline V obj(std::initializer_list<std::pair<string, V>> fields = {}) {
  return V::object(fields);
}
inline V arr(vector<V> values = {}) { return V::array(std::move(values)); }
V parseJson(View s, bool *ok = nullptr);
} // namespace oui

namespace openui {
using Json = oui::Value;
// Parse UTF-8 JSON. On error return null and set *ok to false.
// Check .kind against Json::Null, Bool, Number, String, Array or Object.
// Use .str, .num, .truth(), .items and .keys. Objects keep insertion order.
// json["name"] and json.at(index) return null for missing entries.
// Keep the parent value alive while using references to children.
inline Json parse_json(std::string_view input, bool *ok = nullptr) {
  return oui::parseJson(input, ok);
}
}
