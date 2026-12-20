#include "language.hpp"
#include <charconv>
#include <limits>
namespace oui {
namespace {
V field(const V &v, const string &k) {
  if (v.kind == V::Array || v.kind == V::String) {
    if (k == "length")
      return double(v.kind == V::Array ? v.items.size() : utf16Length(v.str));
    size_t i = 0;
    auto r = std::from_chars(k.data(), k.data() + k.size(), i);
    if (r.ec != std::errc{} || r.ptr != k.data() + k.size())
      return {};
    if (v.kind == V::String)
      return i < v.str.size() && ((unsigned char)v.str[i]) < 128
                 ? V(v.str.substr(i, 1))
                 : V();
    return v.at(i);
  }
  return v[k];
}
V path(const V &v, View key) {
  V cur = v;
  while (!key.empty()) {
    auto i = key.find('.');
    auto next = field(cur, string(key.substr(0, i)));
    cur = std::move(next);
    if (i == View::npos)
      break;
    key.remove_prefix(i + 1);
  }
  return cur;
}
bool equal(const V &a, const V &b) {
  if (a.kind == b.kind)
    return a.kind != V::Object && a.kind != V::Array && a == b;
  if (a.nil() || b.nil())
    return false;
  if (a.kind == V::Array || a.kind == V::Object)
    return equal(a.text(), b);
  if (b.kind == V::Array || b.kind == V::Object)
    return equal(a, b.text());
  return a.numeric(NAN) == b.numeric(NAN);
}
V elementwise(View op, const V &v, double factor) {
  if (v.kind == V::Array) {
    V result = arr();
    for (auto &item : v.items)
      result.add(elementwise(op, item, factor));
    return result;
  }
  double n = v.numeric();
  if (op == "Abs")
    return std::abs(n);
  if (op == "Ceil")
    return std::ceil(n);
  if (op == "Floor")
    return std::floor(n);
  return std::floor(n * factor + 0.5) / factor;
}
// Approximate English collation with primary letter and secondary case weights.
auto sortKey(const string &s) {
  string primary, secondary;
  for (size_t i = 0; i < s.size(); ++i) {
    unsigned char ch = s[i];
    char weight = '0';
    if (ch >= 'A' && ch <= 'Z') {
      ch += 32;
      weight = '1';
    }
    if (ch == 195 && i + 1 < s.size()) {
      auto x = (unsigned char)s[i + 1];
      if (x >= 128 && x <= 191) {
        ++i;
        weight = x < 160 ? '3' : '2';
        ch = "aaaaaaaceeeeiiiidnoooooxouuuuyty"[x & 31];
      }
    }
    primary += char(ch);
    secondary += weight;
  }
  return std::pair{primary, secondary};
}
} // namespace
size_t utf16Length(View text) {
  size_t n = 0;
  for (unsigned char c : text)
    if ((c & 192) != 128)
      n += c >= 240 ? 2 : 1;
  return n;
}
V operation(View op, const V &a, const V &b) {
  if (op == "&&")
    return a.truth() ? b : a;
  if (op == "||")
    return a.truth() ? a : b;
  if (op == "==")
    return equal(a, b);
  if (op == "!=")
    return !equal(a, b);
  if (op == "+" && (a.kind == V::String || b.kind == V::String))
    return a.text() + b.text();
  if (op == "." || op == "[") {
    if (a.nil() || b.nil())
      return {};
    if (a.kind == V::Array) {
      if (op == "[")
        return field(a, number(b.numeric()));
      if (!b.is("length")) {
        V out = arr();
        for (auto &x : a.items)
          out.add(field(x, b.str));
        return out;
      }
    }
    return field(a, b.text());
  }
  double l = a.numeric(), r = b.numeric();
  if (op == "+")
    return l + r;
  if (op == "-")
    return l - r;
  if (op == "*")
    return l * r;
  if (op == "/")
    return r ? l / r : 0.;
  if (op == "%")
    return r ? std::fmod(l, r) : 0.;
  if (op == ">")
    return l > r;
  if (op == "<")
    return l < r;
  if (op == ">=")
    return l >= r;
  if (op == "<=")
    return l <= r;
  return {};
}
V function(View name, const V &args) {
  const auto &a = args.at(0);
  const auto &b = args.at(1);
  const auto &c = args.at(2);
  if (name == "Upper") {
    if (a.kind != V::String)
      return {};
    string s = a.str;
    for (char &ch : s)
      if (ch >= 'a' && ch <= 'z')
        ch -= 32;
    return s;
  }
  if (name == "Round" || name == "Abs" || name == "Floor" || name == "Ceil")
    return elementwise(name, a, std::pow(10, b.numeric()));
  if (name == "Sort") {
    if (a.kind != V::Array)
      return a;
    auto sorted = a;
    // A mixed numeric and textual comparison may not be transitive.
    // Insertion sort does not require a strict weak ordering.
    auto less = [&](const V &x, const V &y) {
      V u = path(x, b.str), v = path(y, b.str);
      if (c.is("desc"))
        std::swap(u, v);
      auto numeric = [](const V &p) {
        return p.kind == V::Number || (p.kind == V::String && !p.str.empty() &&
                                       std::isfinite(p.numeric(NAN)));
      };
      if (numeric(u) && numeric(v))
        return u.numeric() < v.numeric();
      return sortKey(u.text()) < sortKey(v.text());
    };
    for (size_t i = 1; i < sorted.items.size(); ++i)
      for (size_t j = i; j && less(sorted.items[j], sorted.items[j - 1]); --j)
        std::swap(sorted.items[j], sorted.items[j - 1]);
    return sorted;
  }
  if (name == "Filter") {
    V result = arr();
    auto &target = args.at(3);
    if (a.kind == V::Array)
      for (auto &item : a.items) {
        auto v = path(item, b.str);
        if (c.is("contains")
                ? v.text().find(target.text()) != string::npos
                : operation(c.nil() ? "==" : c.str, v, target).truth())
          result.add(item);
      }
    return result;
  }
  size_t len = a.kind == V::Array ? a.items.size() : 0;
  if (name == "Count")
    return double(len);
  if (name == "First" || name == "Last")
    return len ? a.at(name == "Last" ? len - 1 : 0) : V();
  double acc = 0;
  for (size_t i = 0; i < len; ++i) {
    double v = a.at(i).numeric();
    if (name == "Min")
      acc = i ? std::min(acc, v) : v;
    else if (name == "Max")
      acc = i ? std::max(acc, v) : v;
    else
      acc += v;
  }
  return name == "Avg" && len ? acc / double(len) : acc;
}
} // namespace oui
