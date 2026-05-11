#include "github.hpp"
#include <cstdlib>
#include <iostream>

int main() {
    const char* token_env = std::getenv("GITHUB_TOKEN");
    const std::string token = token_env ? token_env : "";

    GitHubClient client(token);

    try {
        std::cout << "Zen: " << client.get_zen() << "\n";

        auto user = client.get_user("torvalds");
        std::cout << "User: " << user.name << " (" << user.login << ")\n";
        std::cout << "Followers: " << user.followers << "\n";

        auto repo = client.get_repo("torvalds", "linux");
        std::cout << "Repo: " << repo.full_name << "\n";
        std::cout << "Stars: " << repo.stargazers_count << "\n";
    } catch (const GitHubError& e) {
        std::cerr << "GitHub error " << e.status_code << ": " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
