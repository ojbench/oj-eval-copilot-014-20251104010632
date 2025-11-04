#pragma once
#ifndef PYTHON_INTERPRETER_EVALVISITOR_H
#define PYTHON_INTERPRETER_EVALVISITOR_H

#include "Python3ParserBaseVisitor.h"
#include "Python3Parser.h"
#include "bigint.h"
#include <variant>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <vector>

class EvalVisitor : public Python3ParserBaseVisitor {
public:
    using BigInt = ::BigInt;
    struct NoneType {};
    using Value = std::variant<NoneType, bool, BigInt, long double, std::string>;

    // program
    std::any visitFile_input(Python3Parser::File_inputContext *ctx) override;
    std::any visitStmt(Python3Parser::StmtContext *ctx) override;
    std::any visitSimple_stmt(Python3Parser::Simple_stmtContext *ctx) override;
    std::any visitSmall_stmt(Python3Parser::Small_stmtContext *ctx) override;

    // statements
    std::any visitExpr_stmt(Python3Parser::Expr_stmtContext *ctx) override;
    std::any visitFlow_stmt(Python3Parser::Flow_stmtContext *ctx) override;
    std::any visitBreak_stmt(Python3Parser::Break_stmtContext *ctx) override;
    std::any visitContinue_stmt(Python3Parser::Continue_stmtContext *ctx) override;
    std::any visitReturn_stmt(Python3Parser::Return_stmtContext *ctx) override;
    std::any visitCompound_stmt(Python3Parser::Compound_stmtContext *ctx) override;
    std::any visitFuncdef(Python3Parser::FuncdefContext *ctx) override;
    std::any visitIf_stmt(Python3Parser::If_stmtContext *ctx) override;
    std::any visitWhile_stmt(Python3Parser::While_stmtContext *ctx) override;
    std::any visitSuite(Python3Parser::SuiteContext *ctx) override;

    // expressions
    std::any visitTest(Python3Parser::TestContext *ctx) override;
    std::any visitOr_test(Python3Parser::Or_testContext *ctx) override;
    std::any visitAnd_test(Python3Parser::And_testContext *ctx) override;
    std::any visitNot_test(Python3Parser::Not_testContext *ctx) override;
    std::any visitComparison(Python3Parser::ComparisonContext *ctx) override;
    std::any visitArith_expr(Python3Parser::Arith_exprContext *ctx) override;
    std::any visitTerm(Python3Parser::TermContext *ctx) override;
    std::any visitFactor(Python3Parser::FactorContext *ctx) override;
    std::any visitAtom_expr(Python3Parser::Atom_exprContext *ctx) override;
    std::any visitAtom(Python3Parser::AtomContext *ctx) override;
    std::any visitFormat_string(Python3Parser::Format_stringContext *ctx) override;
    std::any visitTestlist(Python3Parser::TestlistContext *ctx) override;
    std::any visitArglist(Python3Parser::ArglistContext *ctx) override;

private:
    struct BreakException {};
    struct ContinueException {};
    struct ReturnException { Value value; };

    struct Function { std::vector<std::string> params; Python3Parser::SuiteContext* body{}; };
    std::unordered_map<std::string, Function> functions;

    struct CallFrame { std::unordered_map<std::string, Value> locals; std::unordered_set<std::string> param_names; };
    std::vector<CallFrame> callstack;

    std::unordered_map<std::string, Value> globals;

    // helpers
    static bool isTruthy(const Value &v);
    static std::string toString(const Value &v);
    static long double toFloat(const Value &v);
    static BigInt toInt(const Value &v);

    static Value add(const Value &a, const Value &b);
    static Value sub(const Value &a, const Value &b);
    static Value mul(const Value &a, const Value &b);
    static Value floordiv(const Value &a, const Value &b);
    static Value mod(const Value &a, const Value &b);
    static int compare(const Value &a, const Value &b); // -1,0,1 for a<b,==,>

    // var helpers
    Value getVar(const std::string& name);
    void setVar(const std::string& name, const Value &v, bool is_param);

    // assignment helpers
    static std::vector<std::string> extractNamesFromTestlist(Python3Parser::TestlistContext *ctx);
    static std::string unquote(const std::string &s);
};

#endif//PYTHON_INTERPRETER_EVALVISITOR_H
