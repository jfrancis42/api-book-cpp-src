#include "beast_get.hpp"
#include <iostream>
#include <cstring>

int main(int argc, char *argv[])
{
    if (argc < 4) {
        std::cerr << "Usage: server <host> <port> <target>\n"
                  << "Example: server httpbin.org 80 /get\n";
        return 1;
    }

    try {
        auto resp = beast_get_sync(argv[1], argv[2], argv[3]);
        std::cout << "Status: " << resp.result_int() << "\n"
                  << resp.body() << "\n";
    } catch (const std::exception &ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
