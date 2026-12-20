#include "language.hpp"
#include <bitset>
#include <charconv>
#include <openui/openui.h>
namespace oui {
namespace {
using Class = std::bitset<256>;
Class atom(View &p) {
  Class result;
  if (p.empty())
    return result;
  unsigned char c = p.front();
  p.remove_prefix(1);
  if (c != '\\' || p.empty())
    return result.set(c);
  c = p.front();
  p.remove_prefix(1);
  if (View("dDwWsS").find(char(c)) == View::npos)
    return result.set(c);
  for (int i = 0; i < 256; ++i) {
    bool digit = i >= '0' && i <= '9';
    bool word =
        digit || i == '_' || (i >= 'a' && i <= 'z') || (i >= 'A' && i <= 'Z');
    bool space = i == 32 || (i >= 9 && i <= 13);
    result[i] = (c == 'd' || c == 'D'   ? digit
                 : c == 'w' || c == 'W' ? word
                                        : space) ^
                (c < 'a');
  }
  return result;
}
bool count(View &p, size_t &n) {
  auto r = std::from_chars(p.data(), p.data() + p.size(), n);
  if (r.ec != std::errc{})
    return false;
  p.remove_prefix(r.ptr - p.data());
  return true;
}
// Match a sequence of quantified character classes. Track reachable offsets
// instead of recursive backtracking. Malformed patterns do not throw.
bool pattern(View p, View s) {
  bool anchor = p.starts_with('^');
  if (anchor)
    p.remove_prefix(1);
  size_t n = s.size();
  vector<unsigned char> reachable(n + 1, !anchor), next(n + 1);
  reachable[0] = 1;
  while (!p.empty()) {
    if (p == "$")
      return reachable[n];
    Class set;
    if (p.starts_with('[')) {
      p.remove_prefix(1);
      bool neg = p.starts_with('^');
      if (neg)
        p.remove_prefix(1);
      while (!p.empty() && !p.starts_with(']')) {
        if (p.size() >= 3 && p[0] != '\\' && p[1] == '-' && p[2] != ']') {
          unsigned from = (unsigned char)p[0], to = (unsigned char)p[2];
          if (to < from)
            return true;
          for (unsigned i = from; i <= to; ++i)
            set.set(i);
          p.remove_prefix(3);
        } else
          set |= atom(p);
      }
      if (p.empty())
        return true;
      p.remove_prefix(1);
      if (neg)
        set.flip();
    } else if (p.starts_with('.')) {
      set.set();
      set.reset('\n');
      set.reset('\r');
      p.remove_prefix(1);
    } else
      set = atom(p);
    size_t low = 1, high = 1;
    if (p.starts_with('{')) {
      p.remove_prefix(1);
      if (!count(p, low))
        return true;
      high = low;
      if (p.starts_with(',')) {
        p.remove_prefix(1);
        if (!count(p, high))
          high = n;
      }
      if (!p.starts_with('}'))
        return true;
      p.remove_prefix(1);
    } else if (!p.empty() && View("*+?").find(p.front()) != View::npos) {
      low = p.front() == '+';
      high = p.front() == '?' ? 1 : n;
      p.remove_prefix(1);
    }
    size_t start = 0, last = n + 1;
    for (size_t i = 0; i <= n; ++i) {
      if (i && !set[(unsigned char)s[i - 1]])
        start = i;
      if (i >= low && reachable[i - low])
        last = i - low;
      next[i] = last >= start && last <= i && i - last <= high;
    }
    reachable.swap(next);
  }
  return std::find(reachable.begin(), reachable.end(), 1) != reachable.end();
}
bool emptyValue(const V &v) {
  if (v.has("value"))
    return emptyValue(v["value"]);
  return v.nil() || v.is("") ||
         ((v.kind == V::Array || v.kind == V::Object) && v.items.empty());
}
} // namespace
bool validate(const V &rules, const V &v) {
  bool required = rules["required"].truth();
  if (emptyValue(v))
    return !required;
  if (required && v.kind == V::Object &&
      std::all_of(v.items.begin(), v.items.end(),
                  [](auto &x) { return x == V(false); }))
    return false;
  auto &s = v.str;
  if (rules["email"].truth()) {
    auto at = s.find('@'), dot = s.rfind('.');
    if (!at || at == string::npos || at != s.rfind('@') ||
        dot == string::npos || dot <= at + 1 || dot + 1 >= s.size() ||
        s.find_first_of(" \t\r\n") != string::npos)
      return false;
  }
  if (rules["url"].truth()) {
    auto colon = s.find(':');
    if (!colon || colon == string::npos ||
        s.find_first_of(" \t\r\n") != string::npos)
      return false;
    if ((s.starts_with("http:") || s.starts_with("https:")) &&
        s.find_first_not_of('/', colon + 1) == string::npos)
      return false;
  }
  auto t = trim(s);
  if (t.starts_with('+'))
    t.remove_prefix(1);
  double n = v.num;
  bool numeric =
      v.kind == V::Number ||
      (!t.empty() &&
       std::from_chars(t.data(), t.data() + t.size(), n).ec == std::errc{});
  if (!numeric && rules["numeric"].truth())
    return false;
  for (auto &key : rules.keys) {
    auto &rule = rules[key];
    if (rule.nil() || rule == V(false))
      continue;
    if (numeric && ((key == "min" && n < rule.numeric()) ||
                    (key == "max" && n > rule.numeric())))
      return false;
    if (v.kind == V::String) {
      if (key == "minLength" && double(utf16Length(s)) < rule.numeric())
        return false;
      if (key == "maxLength" && double(utf16Length(s)) > rule.numeric())
        return false;
      if (key == "pattern" && !pattern(rule.str, s))
        return false;
    }
  }
  return true;
}
} // namespace oui
extern "C" int oui_validate_json(const char *rules, size_t nr,
                                 const char *value, size_t nv) {
  if (!rules || !value)
    return 0;
  bool r = false, v = false;
  auto spec = oui::parseJson({rules, nr}, &r),
       data = oui::parseJson({value, nv}, &v);
  return r && v && oui::validate(spec, data);
}
