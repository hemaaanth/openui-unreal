#pragma once

#include <string>

#ifndef _WIN32
#include <termios.h>
#endif

class Keyboard {
public:
    enum class Key { Ignore, Next, Previous, Enter, Backspace, Text, Quit };
    struct Press {
        Key key;
        std::string text;
    };

    Keyboard();
    ~Keyboard();
    Keyboard(const Keyboard&) = delete;
    Keyboard& operator=(const Keyboard&) = delete;
    Press read() const;

private:
#ifndef _WIN32
    termios original{};
#endif
};
