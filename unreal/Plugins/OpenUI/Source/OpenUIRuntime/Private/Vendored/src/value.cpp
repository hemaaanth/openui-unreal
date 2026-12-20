#include <charconv>
#include <openui/json.hpp>
namespace oui {
View trim(View s) {
  constexpr View spaces = " \t\n\r\v\f";
  constexpr View bom = "\xef\xbb\xbf";
  while (!s.empty()) {
    if (spaces.find(s.front()) != View::npos)
      s.remove_prefix(1);
    else if (s.starts_with(bom))
      s.remove_prefix(bom.size());
    else
      break;
  }
  while (!s.empty()) {
    if (spaces.find(s.back()) != View::npos)
      s.remove_suffix(1);
    else if (s.ends_with(bom))
      s.remove_suffix(bom.size());
    else
      break;
  }
  return s;
}
string number(double n) {
  if (!std::isfinite(n))
    return "null";
  if (!n)
    return "0";
  char b[384];
  auto end = std::to_chars(b, b + sizeof b, n,
                           std::abs(n) >= 1e-6 && std::abs(n) < 1e21
                               ? std::chars_format::fixed
                               : std::chars_format::scientific);
  string s(b, end.ptr);
  auto i = s.find("e-0");
  if (i != string::npos)
    s.erase(i + 2, 1);
  return s;
}
bool V::operator==(const V &other) const {
  if (kind != other.kind || num != other.num || str != other.str ||
      items.size() != other.items.size())
    return false;
  if (kind != Object)
    return items == other.items;
  for (size_t i = 0; i < keys.size(); ++i)
    if (!other.has(keys[i]) || !items[i].operator==(other[keys[i]]))
      return false;
  return true;
}
double V::numeric(double fallback) const {
  if (kind == Number || kind == Bool)
    return num;
  if (kind != String)
    return fallback;
  auto s = trim(str);
  if (s.empty())
    return 0;
  if (s.front() == '+')
    s.remove_prefix(1);
  double n = 0;
  auto r = std::from_chars(s.data(), s.data() + s.size(), n);
  return r.ec == std::errc{} && r.ptr == s.data() + s.size() && std::isfinite(n)
             ? n
             : fallback;
}
string V::text() const {
  if (kind == Number && !std::isfinite(num)) {
    if (std::isnan(num))
      return "NaN";
    return num < 0 ? "-Infinity" : "Infinity";
  }
  if (kind == String)
    return str;
  if (kind == Object)
    return "[object Object]";
  if (nil())
    return "";
  if (kind != Array)
    return json();
  string s;
  for (size_t i = 0; i < items.size(); ++i) {
    if (i)
      s += ',';
    s += items[i].text();
  }
  return s;
}
static void hexEscape(string &out, unsigned n) {
  out += "\\u";
  for (int i = 12; i >= 0; i -= 4)
    out += "0123456789abcdef"[(n >> i) & 15];
}
static void quote(string &out, View s) {
  out += '"';
  for (size_t i = 0; i < s.size(); ++i) {
    unsigned char c = s[i];
    if (c == '"' || c == '\\')
      out += '\\';
    if (c < 32)
      hexEscape(out, c);
    else if (c == 0xed && i + 2 < s.size() && (unsigned char)s[i + 1] >= 0xa0) {
      hexEscape(out, 0xd000 | ((s[i + 1] & 63) << 6) | (s[i + 2] & 63));
      i += 2;
    } else
      out += s[i];
  }
  out += '"';
}
static void write(string &out, const V &v) {
  switch (v.kind) {
  case V::Null:
    out += "null";
    break;
  case V::Bool:
    out += v.num ? "true" : "false";
    break;
  case V::Number:
    out += number(v.num);
    break;
  case V::String:
    quote(out, v.str);
    break;
  default:
    bool object = v.kind == V::Object;
    out += object ? '{' : '[';
    for (size_t i = 0; i < v.items.size(); ++i) {
      if (i)
        out += ',';
      if (object) {
        quote(out, v.keys[i]);
        out += ':';
      }
      write(out, v.items[i]);
    }
    out += object ? '}' : ']';
  }
}
string V::json() const {
  string s;
  write(s, *this);
  return s;
}
static void utf8(string &out, unsigned n) {
  if (n <= 127) {
    out += char(n);
    return;
  }
  if (n > 65535) {
    out += char(240 | (n >> 18));
    out += char(128 | ((n >> 12) & 63));
  } else if (n > 2047)
    out += char(224 | (n >> 12));
  if (n > 2047)
    out += char(128 | ((n >> 6) & 63));
  else
    out += char(192 | (n >> 6));
  out += char(128 | (n & 63));
}
struct Reader {
  View src;
  size_t i = 0;
  bool ok = true;
  char peek() const { return i < src.size() ? src[i] : 0; }
  bool take(char c) {
    if (peek() != c)
      return false;
    ++i;
    return true;
  }
  void space() {
    while (peek() && View(" \n\t\r").find(peek()) != View::npos)
      ++i;
  }
  unsigned hex() {
    unsigned n = 0;
    if (src.size() - i < 4) {
      ok = false;
      return 0;
    }
    auto r = std::from_chars(src.data() + i, src.data() + i + 4, n, 16);
    i += 4;
    if (r.ptr != src.data() + i)
      ok = false;
    return n;
  }
  string readString() {
    string s;
    if (!take('"')) {
      ok = false;
      return s;
    }
    while (ok && i < src.size()) {
      if (take('"'))
        return s;
      if ((unsigned char)peek() < 32)
        break;
      if (!take('\\')) {
        s += src[i++];
        continue;
      }
      if (take('u')) {
        unsigned n = hex();
        if (n >= 0xd800 && n < 0xdc00 && src.substr(i, 2) == "\\u") {
          i += 2;
          unsigned lo = hex();
          if (lo >= 0xdc00 && lo < 0xe000)
            n = 65536 + ((n - 0xd800) << 10) + lo - 0xdc00;
          else if (ok)
            i -= 6;
        }
        utf8(s, n);
      } else {
        auto p = View("\"\\/bfnrt").find(peek());
        if (p == View::npos)
          break;
        ++i;
        s += "\"\\/\b\f\n\r\t"[p];
      }
    }
    ok = false;
    return {};
  }
  V read(int depth = 0) {
    space();
    if (depth > 192 || i >= src.size()) {
      ok = false;
      return {};
    }
    if (peek() == '"')
      return readString();
    bool object = peek() == '{';
    if (object || peek() == '[') {
      ++i;
      space();
      V v = object ? obj() : arr();
      char close = object ? '}' : ']';
      if (take(close))
        return v;
      while (ok) {
        if (object) {
          space();
          auto k = readString();
          space();
          if (!ok || !take(':'))
            break;
          v.set(k, read(depth + 1));
        } else
          v.add(read(depth + 1));
        space();
        if (take(close))
          return v;
        if (!take(','))
          break;
      }
      ok = false;
      return {};
    }
    if (src.substr(i, 4) == "null") {
      i += 4;
      return {};
    }
    if (src.substr(i, 4) == "true") {
      i += 4;
      return true;
    }
    if (src.substr(i, 5) == "false") {
      i += 5;
      return false;
    }
    double n = 0;
    auto r = std::from_chars(src.data() + i, src.data() + src.size(), n);
    if (r.ec != std::errc{} || !std::isfinite(n))
      ok = false;
    i = r.ptr - src.data();
    return n;
  }
};
V parseJson(View s, bool *ok) {
  Reader r{s};
  V v = r.read();
  r.space();
  bool valid = r.ok && r.i == s.size();
  if (ok)
    *ok = valid;
  return valid ? v : V{};
}
} // namespace oui
