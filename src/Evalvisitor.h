#pragma once
#ifndef PYTHON_INTERPRETER_EVALVISITOR_H
#define PYTHON_INTERPRETER_EVALVISITOR_H

#include "Python3ParserBaseVisitor.h"
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <variant>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <cmath>
#include <algorithm>

// BigInt implementation for arbitrary precision integers
class BigInt {
public:
    std::string val;
    bool neg;

    BigInt() : val("0"), neg(false) {}
    BigInt(long long n) {
        if (n == 0) {
            val = "0";
            neg = false;
        } else {
            neg = n < 0;
            // Use unsigned to avoid overflow with std::abs(LLONG_MIN)
            unsigned long long abs_n = (n < 0) ? -static_cast<unsigned long long>(n) : static_cast<unsigned long long>(n);
            val = std::to_string(abs_n);
        }
    }
    BigInt(std::string s) {
        if (s.empty()) { val = "0"; neg = false; return; }
        if (s[0] == '-') {
            neg = true;
            val = s.substr(1);
        } else {
            neg = false;
            val = s;
        }
        if (val.empty() || val == "0") {
            val = "0";
            neg = false;
        }
    }

    bool isZero() const { return val == "0"; }

    bool operator<(const BigInt& other) const {
        if (neg != other.neg) return neg;
        if (val.length() != other.val.length()) {
            return neg ? val.length() > other.val.length() : val.length() < other.val.length();
        }
        if (neg) return val > other.val;
        return val < other.val;
    }

    bool operator>(const BigInt& other) const { return other < *this; }
    bool operator<=(const BigInt& other) const { return !(*this > other); }
    bool operator>=(const BigInt& other) const { return !(*this < other); }
    bool operator==(const BigInt& other) const { return neg == other.neg && val == other.val; }
    bool operator!=(const BigInt& other) const { return !(*this == other); }

    BigInt operator-() const {
        if (isZero()) return *this;
        BigInt res = *this;
        res.neg = !res.neg;
        return res;
    }

    BigInt operator+(const BigInt& other) const {
        if (neg == other.neg) {
            BigInt res;
            res.neg = neg;
            res.val = addStrings(val, other.val);
            return res;
        }
        if (compareAbs(*this, other) >= 0) {
            BigInt res;
            res.neg = neg;
            res.val = subStrings(val, other.val);
            if (res.val == "0") res.neg = false;
            return res;
        } else {
            BigInt res;
            res.neg = other.neg;
            res.val = subStrings(other.val, val);
            if (res.val == "0") res.neg = false;
            return res;
        }
    }

    BigInt operator-(const BigInt& other) const {
        return *this + (-other);
    }

    BigInt operator*(const BigInt& other) const {
        BigInt res;
        res.neg = neg != other.neg;
        res.val = multiplyStrings(val, other.val);
        if (res.val == "0") res.neg = false;
        return res;
    }

    std::string toString() const {
        return (neg && !isZero() ? "-" : "") + val;
    }

    static std::pair<BigInt, BigInt> divmod(const BigInt& a, const BigInt& b) {
        if (b.isZero()) throw std::runtime_error("Division by zero");
        
        bool aNeg = a.neg;
        bool bNeg = b.neg;
        BigInt absA = a; absA.neg = false;
        BigInt absB = b; absB.neg = false;

        std::string qStr = "";
        std::string rStr = "";
        for (char c : absA.val) {
            rStr += c;
            while (rStr.size() > 1 && rStr[0] == '0') rStr.erase(0, 1);
            if (rStr == "0") rStr = "0";
            
            int d = 0;
            while (true) {
                BigInt test(d + 1);
                if (absB * test > BigInt(rStr)) break;
                d++;
            }
            qStr += std::to_string(d);
            BigInt dBig(d);
            BigInt prod = dBig * absB;
            BigInt rem; rem.val = subStrings(rStr, prod.val);
            rStr = rem.val;
            if (rStr == "") rStr = "0";
        }
        
        BigInt q; q.val = qStr; q.neg = aNeg != bNeg;
        if (q.val == "0") q.neg = false;
        BigInt r; r.val = rStr; r.neg = aNeg;
        if (r.val == "0") r.neg = false;

        // Python floor division: r must have same sign as b or be zero
        if (!r.isZero() && (r.neg != bNeg)) {
            q = q - BigInt(1);
            r = r + b;
        }
        return {q, r};
    }

private:
    static int compareAbs(const BigInt& a, const BigInt& b) {
        if (a.val.length() != b.val.length()) return a.val.length() < b.val.length() ? -1 : 1;
        return a.val.compare(b.val);
    }

    static std::string addStrings(std::string a, std::string b) {
        std::string res = "";
        int i = a.size() - 1, j = b.size() - 1, carry = 0;
        while (i >= 0 || j >= 0 || carry) {
            int sum = carry + (i >= 0 ? a[i--] - '0' : 0) + (j >= 0 ? b[j--] - '0' : 0);
            res += (sum % 10) + '0';
            carry = sum / 10;
        }
        std::reverse(res.begin(), res.end());
        return res;
    }

    static std::string subStrings(std::string a, std::string b) {
        std::string res = "";
        int i = a.size() - 1, j = b.size() - 1, borrow = 0;
        while (i >= 0) {
            int sub = (a[i--] - '0') - borrow - (j >= 0 ? b[j--] - '0' : 0);
            if (sub < 0) { sub += 10; borrow = 1; } else borrow = 0;
            res += sub + '0';
        }
        while (res.size() > 1 && res.back() == '0') res.pop_back();
        std::reverse(res.begin(), res.end());
        return res;
    }

    static std::string multiplyStrings(std::string a, std::string b) {
        if (a == "0" || b == "0") return "0";
        std::vector<int> res(a.size() + b.size(), 0);
        for (int i = a.size() - 1; i >= 0; i--) {
            for (int j = b.size() - 1; j >= 0; j--) {
                res[i + j + 1] += (a[i] - '0') * (b[j] - '0');
                res[i + j] += res[i + j + 1] / 10;
                res[i + j + 1] %= 10;
            }
        }
        std::string s = "";
        int i = 0;
        while (i < res.size() && res[i] == 0) i++;
        while (i < res.size()) s += std::to_string(res[i++]);
        return s;
    }
};

// Value representation
struct Value {
    enum Type { INT, FLOAT, STR, BOOL, NONE, TUPLE } type;
    std::variant<BigInt, double, std::string, bool, std::monostate, std::vector<Value>> data;

    Value() : type(NONE), data(std::monostate{}) {}
    Value(BigInt i) : type(INT), data(i) {}
    Value(double f) : type(FLOAT), data(f) {}
    Value(std::string s) : type(STR), data(s) {}
    Value(bool b) : type(BOOL), data(b) {}
    Value(std::vector<Value> t) : type(TUPLE), data(t) {}

    std::string toString() const {
        if (type == INT) return std::get<BigInt>(data).toString();
        if (type == FLOAT) {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(6) << std::get<double>(data);
            return oss.str();
        }
        if (type == STR) return std::get<std::string>(data);
        if (type == BOOL) return std::get<bool>(data) ? "True" : "False";
        if (type == NONE) return "None";
        if (type == TUPLE) {
            std::string res = "(";
            auto vec = std::get<std::vector<Value>>(data);
            for (size_t i = 0; i < vec.size(); ++i) {
                res += vec[i].toString() + (i == vec.size() - 1 ? "" : ", ");
            }
            res += ")";
            return res;
        }
        return "";
    }
};

class Scope {
public:
    std::map<std::string, Value> vars;
    Scope* parent;
    Scope(Scope* p = nullptr) : parent(p) {}
    
    Value* get(const std::string& name) {
        if (vars.count(name)) return &vars[name];
        if (parent) return parent->get(name);
        return nullptr;
    }
    
    void set(const std::string& name, Value val) {
        vars[name] = val;
    }
};

class EvalVisitor : public Python3ParserBaseVisitor {
    Scope* globalScope;
    Scope* currentScope;
    bool breakFlag = false;
    bool continueFlag = false;

public:
    EvalVisitor() {
        globalScope = new Scope();
        currentScope = globalScope;
        // Built-ins
        globalScope->set("print", Value("builtin_print"));
        globalScope->set("int", Value("builtin_int"));
        globalScope->set("float", Value("builtin_float"));
        globalScope->set("str", Value("builtin_str"));
        globalScope->set("bool", Value("builtin_bool"));
    }

    ~EvalVisitor() {
        // Simple cleanup for globalScope; nested scopes are handled during visitSuite
    }

    std::any visitFile_input(Python3Parser::File_inputContext *ctx) override;
    std::any visitStmt(Python3Parser::StmtContext *ctx) override;
    std::any visitSimple_stmt(Python3Parser::Simple_stmtContext *ctx) override;
    std::any visitSmall_stmt(Python3Parser::Small_stmtContext *ctx) override;
    std::any visitExpr_stmt(Python3Parser::Expr_stmtContext *ctx) override;
    std::any visitFlow_stmt(Python3Parser::Flow_stmtContext *ctx) override;
    std::any visitBreak_stmt(Python3Parser::Break_stmtContext *ctx) override;
    std::any visitContinue_stmt(Python3Parser::Continue_stmtContext *ctx) override;
    std::any visitReturn_stmt(Python3Parser::Return_stmtContext *ctx) override;
    std::any visitCompound_stmt(Python3Parser::Compound_stmtContext *ctx) override;
    std::any visitIf_stmt(Python3Parser::If_stmtContext *ctx) override;
    std::any visitWhile_stmt(Python3Parser::While_stmtContext *ctx) override;
    std::any visitSuite(Python3Parser::SuiteContext *ctx) override;
    std::any visitTest(Python3Parser::TestContext *ctx) override;
    std::any visitOr_test(Python3Parser::Or_testContext *ctx) override;
    std::any visitAnd_test(Python3Parser::And_testContext *ctx) override;
    std::any visitNot_test(Python3Parser::Not_testContext *ctx) override;
    std::any visitComparison(Python3Parser::ComparisonContext *ctx) override;
    std::any visitComp_op(Python3Parser::Comp_opContext *ctx) override;
    std::any visitArith_expr(Python3Parser::Arith_exprContext *ctx) override;
    std::any visitAddorsub_op(Python3Parser::Addorsub_opContext *ctx) override;
    std::any visitTerm(Python3Parser::TermContext *ctx) override;
    std::any visitMuldivmod_op(Python3Parser::Muldivmod_opContext *ctx) override;
    std::any visitFactor(Python3Parser::FactorContext *ctx) override;
    std::any visitAtom_expr(Python3Parser::Atom_exprContext *ctx) override;
    std::any visitTrailer(Python3Parser::TrailerContext *ctx) override;
    std::any visitAtom(Python3Parser::AtomContext *ctx) override;
    std::any visitFormat_string(Python3Parser::Format_stringContext *ctx) override;
    std::any visitTestlist(Python3Parser::TestlistContext *ctx) override;
    std::any visitArglist(Python3Parser::ArglistContext *ctx) override;
    std::any visitArgument(Python3Parser::ArgumentContext *ctx) override;
    std::any visitFuncdef(Python3Parser::FuncdefContext *ctx) override;
    std::any visitParameters(Python3Parser::ParametersContext *ctx) override;
    std::any visitTypedargslist(Python3Parser::TypedargslistContext *ctx) override;
    std::any visitTfpdef(Python3Parser::TfpdefContext *ctx) override;
};

#endif
