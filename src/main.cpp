#include "common.h"
#include "interpreter.h"
#include "lexer.h"
#include "parser.h"

#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace drit {

const char* kVersion = "0.01 (beta)";

int runFile(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "drit: cannot open file: " << path << '\n';
        return 1;
    }
    std::string source((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    source = prepareSource(std::move(source));

    try {
        Lexer lexer(source);
        Parser parser(lexer.tokenize());
        auto program = parser.parse();
        Interpreter interpreter;
        interpreter.executeBlock(program, interpreter.globals);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "drit: " << error.what() << '\n';
        return 1;
    }
}

void printUsage() {
    std::cout << "drit - drag a .drit file onto this executable or run:\n";
    std::cout << "  drit.exe file.drit\n\n";
    std::cout << "Options:\n";
    std::cout << "  --help       show this help\n";
    std::cout << "  --version    show version and exit\n";
    std::cout << "  --pause      keep the console window open after running\n";
    std::cout << "  --no-pause   exit immediately after running\n";
}

}

#ifdef _WIN32

namespace {

bool hasConsoleOutput() {
    DWORD mode = 0;
    return GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) != 0;
}

}

#endif

int main(int argc, char** argv) {
    int pauseMode = 0;
    std::vector<std::string> files;
    bool interactiveOutput = false;

#ifdef _WIN32
    interactiveOutput = hasConsoleOutput();
#endif

    for (int i = 1; i < argc; ++i) {
        std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            drit::printUsage();
            return 0;
        }
        if (argument == "--version" || argument == "--v" || argument == "-v" || argument == "-version" || argument == "-V") {
            std::cout << drit::kVersion << '\n';
            return 0;
        }
        if (argument == "--pause") pauseMode = 1;
        else if (argument == "--no-pause") pauseMode = -1;
        else files.push_back(argument);
    }

    bool shouldPause = pauseMode == 1 || (pauseMode == 0 && interactiveOutput);

    if (files.empty()) {
        drit::printUsage();
        if (shouldPause) {
std::cout << "\nClose this console window or press Enter to exit...";
            std::cout.flush();
            std::cin.get();
        }
        return 0;
    }

    int result = 0;
    for (const auto& file : files) result = drit::runFile(file);

    if (shouldPause) {
        std::cout << "\nClose this console window or press Enter to exit...";
        std::cout.flush();
        std::cin.get();
    }

    return result;
}