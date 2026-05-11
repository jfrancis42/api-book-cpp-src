#include "github.hpp"
#include <cstdlib>
#include <iostream>

int main() {
    const char* env = std::getenv("GITHUB_TOKEN");
    GitHubClient client(env ? env : "");

    try {
        auto user = client.get_user("torvalds");
        std::cout << "Login: " << user.login << "\n";
        std::cout << "Name:  " << user.name << "\n";
        std::cout << "Bio:   " << user.bio.value_or("(none)") << "\n";
        std::cout << "Repos: " << user.public_repos << "\n";

        // Demonstrate to_json serialisation
        std::cout << "\nAs JSON:\n"
                  << user.to_json().dump(2) << "\n";
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
