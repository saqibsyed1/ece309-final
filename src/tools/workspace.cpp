#include "tools/workspace.h"

bool Workspace::resolve(std::string_view user_path, std::filesystem::path* out,
                        std::string* reason) const {
    try {
        reason->clear();
        if (user_path.empty()) { *reason = "empty path"; return false; }
        if (user_path.find('\0') != std::string_view::npos) {
            *reason = "path contains NUL";
            return false;
        }
        const std::filesystem::path p{std::string(user_path)};
        if (p.is_absolute() || p.has_root_path()) {
            *reason = "absolute paths are not allowed";
            return false;
        }
        const auto n = p.lexically_normal();
        if (n.begin() != n.end() && *n.begin() == "..") {
            *reason = "path escapes workspace";
            return false;
        }
        *out = n == "." ? root() : root() / n;
        return true;
    } catch (...) {
        try { *reason = "invalid path"; } catch (...) {}
        return false;
    }
}
