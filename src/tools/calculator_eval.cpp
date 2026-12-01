#include "tools/calculator.h"
#include <stack>

namespace {
using Kind = CalcToken::Kind;
int precedence(Kind op) {
    if (op == Kind::Plus || op == Kind::Minus) return 1;
    if (op == Kind::Times || op == Kind::Divide) return 2;
    return 0;
}
bool apply(std::stack<double>& values, std::stack<Kind>& ops, std::string* error) {
    if (ops.empty() || values.size() < 2 || precedence(ops.top()) == 0) {
        *error = "invalid expression";
        return false;
    }
    const auto op = ops.top(); ops.pop();
    const double right = values.top(); values.pop();
    const double left = values.top(); values.pop();
    if (op == Kind::Divide && right == 0.0) {
        *error = "division by zero";
        return false;
    }
    switch (op) {
        case Kind::Plus: values.push(left + right); break;
        case Kind::Minus: values.push(left - right); break;
        case Kind::Times: values.push(left * right); break;
        case Kind::Divide: values.push(left / right); break;
        default: return false;
    }
    return true;
}
}
bool calc_evaluate(const std::vector<CalcToken>& tokens, double* out, std::string* error) {
    if (!error) return false;
    error->clear();
    auto invalid = [&]() { *error = "invalid expression"; return false; };
    if (!out || tokens.empty()) return invalid();
    std::stack<double> values;
    std::stack<Kind> ops;
    bool need_value = true;
    for (const auto& token : tokens) {
        const auto kind = token.kind;
        if (kind == Kind::Number) {
            if (!need_value) return invalid();
            values.push(token.value);
            need_value = false;
        } else if (kind == Kind::LParen) {
            if (!need_value) return invalid();
            ops.push(kind);
        } else if (kind == Kind::RParen) {
            if (need_value) return invalid();
            while (!ops.empty() && ops.top() != Kind::LParen)
                if (!apply(values, ops, error)) return false;
            if (ops.empty()) return invalid();
            ops.pop();
        } else if (precedence(kind) != 0) {
            if (need_value) return invalid();
            while (!ops.empty() && precedence(ops.top()) >= precedence(kind))
                if (!apply(values, ops, error)) return false;
            ops.push(kind);
            need_value = true;
        } else { return invalid(); }
    }
    if (need_value) return invalid();
    while (!ops.empty())
        if (!apply(values, ops, error)) return false;
    if (values.size() != 1) return invalid();
    *out = values.top();
    return true;
}
