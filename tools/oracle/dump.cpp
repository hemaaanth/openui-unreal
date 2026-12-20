#include "language.hpp"
#include <fstream>
#include <iostream>
#include <openui/openui.hpp>
#include <string>
// Reserve one leading NUL for non-finite numbers. Double any leading
// NUL in actual string values so no input can impersonate a number.
static void encode(oui::V &v) {
  if (v.kind == oui::V::Number && !std::isfinite(v.num))
    v = '\0' + v.text();
  else if (v.kind == oui::V::String && v.str.starts_with('\0'))
    v.str.insert(v.str.begin(), '\0');
  for (auto &child : v.items)
    encode(child);
}
static std::string dump(openui::Session &stream) {
  auto value = oui::snapshotValue(stream.get());
  encode(value);
  return value.json();
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  std::ifstream lib(argv[1], std::ios::binary);
  if (!lib)
    return 2;
  std::string schema(std::istreambuf_iterator<char>(lib), {});
  std::string input(std::istreambuf_iterator<char>(std::cin), {});
  openui::Session stream(schema);
  std::string_view text = input;
  for (size_t cut = 0; cut <= text.size(); ++cut) {
    stream.reset();
    stream.push(text.substr(0, cut));
    std::cout << dump(stream) << '\n';
    stream.push(text.substr(cut));
    stream.end();
    std::cout << dump(stream) << '\n';
  }
  return !std::cout;
}
