
// src/policy/policy_chain.cpp — Spec §5.3

#include "policy/policy_chain.h"

#include <optional>
#include <utility>

bool PolicyChain::add(std::unique_ptr<Policy> child) {
    // Check for null before adding the policy
    if (child == nullptr) {
        return false;
    }
    children_.push_back(std::move(child));
    return true;
}

std::size_t PolicyChain::size() const noexcept { return children_.size(); }

Decision PolicyChain::evaluate(const CommandRequest& req) {
    // Deny if no policies are configured
    if (children_.empty()) {
        return Decision::deny("no policies configured", "chain");
    }

    // Check policies in order and save the first Ask
    std::optional<Decision> first_ask;
    for (const auto& child : children_) {
        Decision d = child->evaluate(req);
        if (d.kind == Decision::Kind::Deny) {
            return d;
        }
        if (d.kind == Decision::Kind::Ask && !first_ask.has_value()) {
            first_ask = std::move(d);
        }
    }

    // Return the first Ask if no policy denied the request
    if (first_ask.has_value()) {
        return *first_ask;
    }
    return Decision::allow("all policies allowed the command", "chain");
}
