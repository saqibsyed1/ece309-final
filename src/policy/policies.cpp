
// src/policy/policies.cpp — Spec §5.2

#include "policy/policies.h"

#include <string>
#include <utility>

AllowlistPolicy::AllowlistPolicy(const std::vector<std::string>& programs)
    : programs_(programs.begin(), programs.end()) {}

Decision AllowlistPolicy::evaluate(const CommandRequest& req) {
    // Check if the program is on the allowed list
    // Deny the command if the program is not listed
    if (programs_.count(req.program) > 0) {
        return Decision::allow("'" + req.program + "' is on the allowlist", name());
    }
    return Decision::deny("'" + req.program + "' is not on the allowlist", name());
}

ArgumentPatternPolicy::ArgumentPatternPolicy(std::vector<std::string> patterns)
    : patterns_(std::move(patterns)) {}

Decision ArgumentPatternPolicy::evaluate(const CommandRequest& req) {
    // Check the command for any blocked patterns
    // Skip empty patterns and deny if a match is found
    const std::string commandLine = req.command_line();
    for (const std::string& pattern : patterns_) {
        if (pattern.empty()) continue;
        if (commandLine.find(pattern) != std::string::npos) {
            return Decision::deny("command contains blocked pattern '" + pattern + "'", name());
        }
    }
    return Decision::allow("no blocked pattern found", name());
}

ConfirmPolicy::ConfirmPolicy(const std::vector<std::string>& programs)
    : programs_(programs.begin(), programs.end()) {}

Decision ConfirmPolicy::evaluate(const CommandRequest& req) {

    if (programs_.count(req.program) > 0) {
        return Decision::ask("'" + req.program + "' requires confirmation", name());
    }
    return Decision::allow("'" + req.program + "' does not need confirmation", name());
}

RateLimitPolicy::RateLimitPolicy(std::size_t max_commands, double window_seconds, const Clock& clock)
    : max_(max_commands), window_(window_seconds), clock_(clock) {}

Decision RateLimitPolicy::evaluate(const CommandRequest& req) {
    // Track allowed commands within the time window
    // Remove old timestamps that are outside the window
    // Deny new commands if the limit has been reached
    // A limit of zero blocks all commands
    (void)req;
    const double currentTime = clock_.now_seconds();
    while (!times_.empty() && currentTime - times_.front() >= window_) {
        times_.pop();
    }
    if (times_.size() >= max_) {
        return Decision::deny("rate limit exceeded", name());
    }
    times_.push(currentTime);
    return Decision::allow("within rate limit", name());
}

std::size_t RateLimitPolicy::tracked() const noexcept { return times_.size(); }
