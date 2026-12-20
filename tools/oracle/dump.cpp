#include <fstream>
#include <iostream>
#include <openui/openui.hpp>
#include <string>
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
    std::cout << stream.snapshot() << '\n';
    stream.push(text.substr(cut));
    stream.end();
    std::cout << stream.snapshot() << '\n';
  }
  return !std::cout;
}
