
// src/skills/dep_graph.cpp — Spec §6.2

#include "skills/dep_graph.h"

#include <algorithm>
#include <unordered_set>

namespace {

using Graph = std::unordered_map<std::string, std::vector<std::string>>;

enum Color { kWhite = 0, kGray = 1, kBlack = 2 };

// DFS to check dependencies and find cycles
// White = unvisited, gray = current path, black = finished
bool dfs(const Graph& graph, const std::string& node,
         std::unordered_map<std::string, int>& color,
         std::vector<std::string>& path,
         std::vector<std::string>* out, std::string* error) {
    color[node] = kGray;
    path.push_back(node);

    for (const std::string& requirement : graph.at(node)) {
        if (graph.find(requirement) == graph.end()) {
            *error = "missing: " + requirement + " (required by " + node + ")";
            return false;
        }

        auto found = color.find(requirement);
        const int currentColor = (found == color.end()) ? kWhite : found->second;

        if (currentColor == kGray) {
            auto start = std::find(path.begin(), path.end(), requirement);
            std::string message = "cycle: ";
            for (auto position = start; position != path.end(); ++position) {
                message += *position + " -> ";
            }
            message += requirement;
            *error = message;
            return false;
        }
        if (currentColor == kWhite) {
            if (!dfs(graph, requirement, color, path, out, error)) return false;
        }
    }

    path.pop_back();
    color[node] = kBlack;
    out->push_back(node);
    return true;
}

}  // namespace

bool DepGraph::add_node(const std::string& name) {
    // Add a node if it does not already exist
    if (requires_.find(name) != requires_.end()) return false;
    requires_.emplace(name, std::vector<std::string>{});
    return true;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    // Add a dependency and prevent duplicate edges
    auto found = requires_.find(from);
    if (found == requires_.end()) return false;

    std::vector<std::string>& requirements = found->second;
    if (std::find(requirements.begin(), requirements.end(), to) != requirements.end()) return false;

    requirements.push_back(to);
    required_by_[to].push_back(from);
    return true;
}

bool DepGraph::has_node(const std::string& name) const {
    return requires_.find(name) != requires_.end();
}

std::size_t DepGraph::node_count() const noexcept {
    return requires_.size();
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    // Return an empty list if the node does not exist
    static const std::vector<std::string> kNone;
    auto found = requires_.find(name);
    return (found == requires_.end()) ? kNone : found->second;
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    // Check the root and find the dependency order
    if (requires_.find(root) == requires_.end()) {
        *error = "unknown: " + root;
        return false;
    }

    out->clear();
    std::unordered_map<std::string, int> color;
    std::vector<std::string> path;
    return dfs(requires_, root, color, path, out, error);
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    // Use BFS to find all nodes that depend on this node
    // Sort each level alphabetically
    std::vector<std::string> result;
    std::unordered_set<std::string> seen{name};
    std::vector<std::string> level{name};

    while (!level.empty()) {
        std::vector<std::string> nextLevel;
        for (const std::string& node : level) {
            auto found = required_by_.find(node);
            if (found == required_by_.end()) continue;
            for (const std::string& dependent : found->second) {
                if (seen.insert(dependent).second) {
                    nextLevel.push_back(dependent);
                }
            }
        }
        std::sort(nextLevel.begin(), nextLevel.end());
        result.insert(result.end(), nextLevel.begin(), nextLevel.end());
        level = std::move(nextLevel);
    }
    return result;
}
