#include "Evalvisitor.h"
#include <iostream>
#include <iomanip>
#include <cassert>
#include <sstream>
#include <cmath>

using std::any;
using std::any_cast;
using std::string;
using std::vector;

// ---------- Utility helpers ----------
static bool hasChar(const std::string &s, char c){ return s.find(c) != std::string::npos; }

std::string EvalVisitor::unquote(const std::string &s) {
    if (s.size() >= 2 && ((s.front()=='"' && s.back()=='"') || (s.front()=='\'' && s.back()=='\'')))
        return s.substr(1, s.size()-2);
    return s;
}

bool EvalVisitor::isTruthy(const Value &v) {
    if (std::holds_alternative<NoneType>(v)) return false;
    if (auto b = std::get_if<bool>(&v)) return *b;
    if (auto i = std::get_if<BigInt>(&v)) return *i != 0;
    if (auto f = std::get_if<long double>(&v)) return *f != 0.0L;
    if (auto s = std::get_if<std::string>(&v)) return !s->empty();
    return false;
}

std::string EvalVisitor::toString(const Value &v) {
    if (std::holds_alternative<NoneType>(v)) return "None";
    if (auto b = std::get_if<bool>(&v)) return *b ? "True" : "False";
    if (auto i = std::get_if<BigInt>(&v)) return i->toString();
    if (auto f = std::get_if<long double>(&v)) {
        std::ostringstream os; os<<std::fixed<<std::setprecision(6)<< (double)(*f);
        return os.str();
    }
    if (auto s = std::get_if<std::string>(&v)) return *s;
    return "";
}

long double EvalVisitor::toFloat(const Value &v) {
    if (auto f = std::get_if<long double>(&v)) return *f;
    if (auto i = std::get_if<BigInt>(&v)) return std::stold(i->toString());
    if (auto b = std::get_if<bool>(&v)) return *b ? 1.0L : 0.0L;
    if (auto s = std::get_if<std::string>(&v)) return std::stold(*s);
    return 0.0L;
}

EvalVisitor::BigInt EvalVisitor::toInt(const Value &v) {
    if (auto i = std::get_if<BigInt>(&v)) return *i;
    if (auto b = std::get_if<bool>(&v)) return *b ? 1 : 0;
    if (auto f = std::get_if<long double>(&v)) return BigInt((long long)(*f));
    if (auto s = std::get_if<std::string>(&v)) return BigInt(*s);
    return 0;
}

EvalVisitor::Value EvalVisitor::add(const Value &a, const Value &b){
    if (std::holds_alternative<std::string>(a) && std::holds_alternative<std::string>(b))
        return std::get<std::string>(a) + std::get<std::string>(b);
    if (std::holds_alternative<long double>(a) || std::holds_alternative<long double>(b))
        return toFloat(a) + toFloat(b);
    return toInt(a) + toInt(b);
}

EvalVisitor::Value EvalVisitor::sub(const Value &a, const Value &b){
    if (std::holds_alternative<long double>(a) || std::holds_alternative<long double>(b))
        return toFloat(a) - toFloat(b);
    return toInt(a) - toInt(b);
}

EvalVisitor::Value EvalVisitor::mul(const Value &a, const Value &b){
    if (std::holds_alternative<std::string>(a) && (std::holds_alternative<BigInt>(b) || std::holds_alternative<bool>(b))) {
        auto n = toInt(b);
        if (n < BigInt(0)) return std::string("");
        std::string ns = n.toString();
        size_t rep = 0;
        for (char c : ns){ rep = rep*10 + (size_t)(c-'0'); }
        std::string s = std::get<std::string>(a), r; r.reserve(s.size()* rep);
        for (size_t i=0;i<rep;++i) r += s;
        return r;
    }
    if (std::holds_alternative<std::string>(b) && (std::holds_alternative<BigInt>(a) || std::holds_alternative<bool>(a)))
        return mul(b,a);
    if (std::holds_alternative<long double>(a) || std::holds_alternative<long double>(b))
        return toFloat(a) * toFloat(b);
    return toInt(a) * toInt(b);
}

static EvalVisitor::BigInt floorDivInt(EvalVisitor::BigInt a, EvalVisitor::BigInt b){
    EvalVisitor::BigInt q = a / b; EvalVisitor::BigInt r = a % b;
    EvalVisitor::BigInt zero(0);
    if (!(r==zero) && ((a<zero) != (b<zero))) q = q - EvalVisitor::BigInt(1);
    return q;
}

EvalVisitor::Value EvalVisitor::floordiv(const Value &a, const Value &b){
    auto ai = toInt(a); auto bi = toInt(b);
    return floorDivInt(ai, bi);
}

EvalVisitor::Value EvalVisitor::mod(const Value &a, const Value &b){
    auto ai = toInt(a); auto bi = toInt(b);
    auto q = floorDivInt(ai, bi);
    return ai - q * bi;
}

int EvalVisitor::compare(const Value &a, const Value &b){
    if (std::holds_alternative<std::string>(a) && std::holds_alternative<std::string>(b)){
        const auto &sa = std::get<std::string>(a), &sb = std::get<std::string>(b);
        if (sa<sb) return -1; if (sa>sb) return 1; return 0;
    }
    // numeric compare
    if (std::holds_alternative<long double>(a) || std::holds_alternative<long double>(b)){
        auto fa = toFloat(a), fb = toFloat(b);
        if (fa<fb) return -1; if (fa>fb) return 1; return 0;
    }
    auto ia = toInt(a), ib = toInt(b);
    if (ia<ib) return -1; if (ia>ib) return 1; return 0;
}

// ---------- Visitor implementations ----------
any EvalVisitor::visitFile_input(Python3Parser::File_inputContext *ctx){
    for (auto st : ctx->stmt()) visit(st);
    return Value{NoneType{}};
}

any EvalVisitor::visitStmt(Python3Parser::StmtContext *ctx){
    if (ctx->simple_stmt()) return visit(ctx->simple_stmt());
    return visit(ctx->compound_stmt());
}

any EvalVisitor::visitSimple_stmt(Python3Parser::Simple_stmtContext *ctx){
    return visit(ctx->small_stmt());
}

any EvalVisitor::visitSmall_stmt(Python3Parser::Small_stmtContext *ctx){
    if (ctx->expr_stmt()) return visit(ctx->expr_stmt());
    return visit(ctx->flow_stmt());
}

static std::vector<EvalVisitor::Value> evalTestlistValues(EvalVisitor &v, Python3Parser::TestlistContext *tl){
    std::vector<EvalVisitor::Value> res;
    for (auto t : tl->test()) res.push_back(any_cast<EvalVisitor::Value>(v.visit(t)));
    return res;
}

std::vector<std::string> EvalVisitor::extractNamesFromTestlist(Python3Parser::TestlistContext *ctx){
    std::vector<std::string> names; names.reserve(ctx->test().size());
    for (auto t : ctx->test()){
        // descend fixed path to NAME
        auto ot = t->or_test();
        if (!ot || ot->and_test().size()!=1) { names.emplace_back(""); continue; }
        auto at = ot->and_test(0);
        if (!at || at->not_test().size()!=1) { names.emplace_back(""); continue; }
        auto nt = at->not_test(0);
        if (!nt || nt->comparison()->arith_expr().size()!=1) { names.emplace_back(""); continue; }
        auto cmp = nt->comparison();
        auto ae = cmp->arith_expr(0);
        if (!ae || ae->term().size()!=1) { names.emplace_back(""); continue; }
        auto te = ae->term(0);
        if (!te || te->factor().size()!=1) { names.emplace_back(""); continue; }
        auto fa = te->factor(0);
        auto ae2 = fa->atom_expr();
        if (!ae2) { names.emplace_back(""); continue; }
        auto atom = ae2->atom();
        if (!atom || !atom->NAME()) { names.emplace_back(""); continue; }
        names.push_back(atom->NAME()->getText());
    }
    return names;
}

any EvalVisitor::visitExpr_stmt(Python3Parser::Expr_stmtContext *ctx){
    // Augmented assignment
    if (ctx->augassign()){
        auto names = extractNamesFromTestlist(ctx->testlist(0));
        if (names.size()!=1 || names[0].empty()) return Value{NoneType{}};
        auto rhs_vals = evalTestlistValues(*this, ctx->testlist(1));
        Value rhs = rhs_vals.empty()? Value{NoneType{}} : rhs_vals[0];
        string op;
        if (ctx->augassign()->ADD_ASSIGN()) op = "+=";
        else if (ctx->augassign()->SUB_ASSIGN()) op = "-=";
        else if (ctx->augassign()->MULT_ASSIGN()) op = "*=";
        else if (ctx->augassign()->DIV_ASSIGN()) op = "/=";
        else if (ctx->augassign()->IDIV_ASSIGN()) op = "//=";
        else if (ctx->augassign()->MOD_ASSIGN()) op = "%=";
        Value cur = getVar(names[0]);
        Value nv;
        if (op=="+=") nv = add(cur, rhs);
        else if (op=="-=") nv = sub(cur, rhs);
        else if (op=="*=") nv = mul(cur, rhs);
        else if (op=="//=") nv = floordiv(cur, rhs);
        else if (op=="%=") nv = mod(cur, rhs);
        else if (op=="/=") nv = Value{ (long double)(toFloat(cur) / toFloat(rhs)) };
        setVar(names[0], nv, !callstack.empty() && callstack.back().param_names.count(names[0]));
        return nv;
    }

    // Simple assignment or expression
    if (!ctx->ASSIGN().empty()){
        // Chain or tuple assignment
        size_t nlists = ctx->testlist().size();
        auto rhs_vals = evalTestlistValues(*this, ctx->testlist(nlists-1));
        for (size_t li=0; li<nlists-1; ++li){
            auto names = extractNamesFromTestlist(ctx->testlist(li));
            if (names.size()==1){
                setVar(names[0], rhs_vals.empty()? Value{NoneType{}} : rhs_vals[0], !callstack.empty() && callstack.back().param_names.count(names[0]));
            }else{
                for (size_t i=0;i<names.size() && i<rhs_vals.size();++i)
                    if (!names[i].empty()) setVar(names[i], rhs_vals[i], !callstack.empty() && callstack.back().param_names.count(names[i]));
            }
        }
        return Value{NoneType{}};
    }

    // expression statement (e.g., function call)
    auto vals = evalTestlistValues(*this, ctx->testlist(0));
    return vals.empty()? Value{NoneType{}} : vals.back();
}

any EvalVisitor::visitFlow_stmt(Python3Parser::Flow_stmtContext *ctx){
    if (ctx->break_stmt()) return visit(ctx->break_stmt());
    if (ctx->continue_stmt()) return visit(ctx->continue_stmt());
    return visit(ctx->return_stmt());
}

any EvalVisitor::visitBreak_stmt(Python3Parser::Break_stmtContext * /*ctx*/){ throw BreakException{}; }
any EvalVisitor::visitContinue_stmt(Python3Parser::Continue_stmtContext * /*ctx*/){ throw ContinueException{}; }
any EvalVisitor::visitReturn_stmt(Python3Parser::Return_stmtContext *ctx){
    Value v = Value{NoneType{}};
    if (ctx->testlist()) v = any_cast<Value>(visit(ctx->testlist()));
    throw ReturnException{v};
}

any EvalVisitor::visitCompound_stmt(Python3Parser::Compound_stmtContext *ctx){
    if (ctx->if_stmt()) return visit(ctx->if_stmt());
    if (ctx->while_stmt()) return visit(ctx->while_stmt());
    if (ctx->funcdef()) return visit(ctx->funcdef());
    return Value{NoneType{}};
}

any EvalVisitor::visitIf_stmt(Python3Parser::If_stmtContext *ctx){
    auto tests = ctx->test();
    auto suites = ctx->suite();
    for (size_t i=0;i<tests.size();++i){
        Value v = any_cast<Value>(visit(tests[i]));
        if (isTruthy(v)) return visit(suites[i]);
    }
    if (ctx->ELSE()) return visit(suites.back());
    return Value{NoneType{}};
}

any EvalVisitor::visitWhile_stmt(Python3Parser::While_stmtContext *ctx){
    for(;;){
        Value cond = any_cast<Value>(visit(ctx->test()));
        if (!isTruthy(cond)) break;
        try { visit(ctx->suite()); }
        catch (ContinueException &) { continue; }
        catch (BreakException &) { break; }
    }
    return Value{NoneType{}};
}

any EvalVisitor::visitSuite(Python3Parser::SuiteContext *ctx){
    if (ctx->simple_stmt()) return visit(ctx->simple_stmt());
    for (auto st : ctx->stmt()) visit(st);
    return Value{NoneType{}};
}

any EvalVisitor::visitTest(Python3Parser::TestContext *ctx){ return visit(ctx->or_test()); }

any EvalVisitor::visitOr_test(Python3Parser::Or_testContext *ctx){
    Value acc = any_cast<Value>(visit(ctx->and_test(0)));
    for (size_t i=1;i<ctx->and_test().size();++i){
        if (isTruthy(acc)) return acc; // short-circuit
        acc = any_cast<Value>(visit(ctx->and_test(i)));
    }
    return acc;
}

any EvalVisitor::visitAnd_test(Python3Parser::And_testContext *ctx){
    Value acc = any_cast<Value>(visit(ctx->not_test(0)));
    for (size_t i=1;i<ctx->not_test().size();++i){
        if (!isTruthy(acc)) return acc; // short-circuit
        acc = any_cast<Value>(visit(ctx->not_test(i)));
    }
    return acc;
}

any EvalVisitor::visitNot_test(Python3Parser::Not_testContext *ctx){
    if (ctx->NOT()){
        Value v = any_cast<Value>(visit(ctx->not_test()));
        return Value{!isTruthy(v)};
    }
    return visit(ctx->comparison());
}

any EvalVisitor::visitComparison(Python3Parser::ComparisonContext *ctx){
    auto exprs = ctx->arith_expr();
    Value left = any_cast<Value>(visit(exprs[0]));
    if (exprs.size()==1) return left;
    auto ops = ctx->comp_op();
    for (size_t i=1;i<exprs.size();++i){
        Value right = any_cast<Value>(visit(exprs[i]));
        int cmp = compare(left, right);
        bool ok = false;
        auto op = ops[i-1];
        if (op->LESS_THAN()) ok = (cmp<0);
        else if (op->GREATER_THAN()) ok = (cmp>0);
        else if (op->EQUALS()) ok = (cmp==0);
        else if (op->GT_EQ()) ok = (cmp>=0);
        else if (op->LT_EQ()) ok = (cmp<=0);
        else if (op->NOT_EQ_2()) ok = (cmp!=0);
        if (!ok) return Value{false};
        left = right;
    }
    return Value{true};
}

any EvalVisitor::visitArith_expr(Python3Parser::Arith_exprContext *ctx){
    Value v = any_cast<Value>(visit(ctx->term(0)));
    for (size_t i=1;i<ctx->term().size();++i){
        auto op = ctx->addorsub_op(i-1);
        Value rhs = any_cast<Value>(visit(ctx->term(i)));
        if (op->ADD()) v = add(v, rhs); else v = sub(v, rhs);
    }
    return v;
}

any EvalVisitor::visitTerm(Python3Parser::TermContext *ctx){
    Value v = any_cast<Value>(visit(ctx->factor(0)));
    for (size_t i=1;i<ctx->factor().size();++i){
        auto op = ctx->muldivmod_op(i-1);
        Value rhs = any_cast<Value>(visit(ctx->factor(i)));
        if (op->STAR()) v = mul(v, rhs);
        else if (op->DIV()) v = Value{ (long double) (toFloat(v) / toFloat(rhs)) };
        else if (op->IDIV()) v = floordiv(v, rhs);
        else if (op->MOD()) v = mod(v, rhs);
    }
    return v;
}

any EvalVisitor::visitFactor(Python3Parser::FactorContext *ctx){
    if (ctx->ADD()) return visit(ctx->factor());
    if (ctx->MINUS()){
        Value v = any_cast<Value>(visit(ctx->factor()));
        if (std::holds_alternative<long double>(v)) return Value{ -std::get<long double>(v) };
        return Value{ -toInt(v) };
    }
    return visit(ctx->atom_expr());
}

any EvalVisitor::visitAtom_expr(Python3Parser::Atom_exprContext *ctx){
    auto a = ctx->atom();
    if (!ctx->trailer()) return visit(a);

    // function call
    if (a->NAME()){
        string fname = a->NAME()->getText();
        // collect args
        vector<Value> args;
        if (ctx->trailer()->arglist()){
            auto argv_any = visit(ctx->trailer()->arglist());
            args = any_cast<vector<Value>>(argv_any);
        }
        // builtins
        if (fname == "print"){
            for (size_t i=0;i<args.size();++i){
                if (i) std::cout << ' ';
                std::cout << toString(args[i]);
            }
            std::cout << '\n';
            return Value{NoneType{}};
        }
        if (fname == "int"){
            EvalVisitor::BigInt iv = args.empty()? 0 : toInt(args[0]);
            return Value{iv};
        }
        if (fname == "float"){
            long double fv = args.empty()? 0.0L : toFloat(args[0]);
            return Value{fv};
        }
        if (fname == "str"){
            return Value{ args.empty()? std::string("") : toString(args[0]) };
        }
        if (fname == "bool"){
            return Value{ args.empty()? false : isTruthy(args[0]) };
        }
        // user-defined
        auto itf = functions.find(fname);
        if (itf != functions.end()){
            const Function &fn = itf->second;
            CallFrame frame; frame.param_names.clear();
            for (size_t i=0;i<fn.params.size() && i<args.size(); ++i){
                frame.locals[fn.params[i]] = args[i];
                frame.param_names.insert(fn.params[i]);
            }
            callstack.push_back(std::move(frame));
            Value ret = Value{NoneType{}};
            try { visit(fn.body); }
            catch (ReturnException &re){ ret = re.value; }
            callstack.pop_back();
            return ret;
        }
        // unknown function: do nothing
        return Value{NoneType{}};
    }

    return Value{NoneType{}};
}

any EvalVisitor::visitAtom(Python3Parser::AtomContext *ctx){
    if (ctx->NAME()){
        return getVar(ctx->NAME()->getText());
    }
    if (ctx->NUMBER()){
        auto txt = ctx->NUMBER()->getText();
        if (hasChar(txt, '.') ) return Value{ (long double) std::stold(txt) };
        EvalVisitor::BigInt bi = EvalVisitor::BigInt(txt);
        return Value{bi};
    }
    if (ctx->TRUE()) return Value{true};
    if (ctx->FALSE()) return Value{false};
    if (ctx->NONE()) return Value{NoneType{}};
    if (!ctx->STRING().empty()){
        std::string res;
        for (auto s : ctx->STRING()) res += unquote(s->getText());
        return Value{res};
    }
    if (ctx->OPEN_PAREN()) return visit(ctx->test());
    if (ctx->format_string()) return visit(ctx->format_string());
    return Value{NoneType{}};
}

any EvalVisitor::visitTestlist(Python3Parser::TestlistContext *ctx){
    vector<Value> vals; vals.reserve(ctx->test().size());
    for (auto t: ctx->test()) vals.push_back(any_cast<Value>(visit(t)));
    if (vals.size()==1) return vals[0];
    return vals; // allow multi-values for assignments
}

any EvalVisitor::visitArglist(Python3Parser::ArglistContext *ctx){
    vector<Value> args; args.reserve(ctx->argument().size());
    for (auto arg : ctx->argument()){
        // only positional supported
        args.push_back(any_cast<Value>(visit(arg->test(0))));
    }
    return args;
}

any EvalVisitor::visitFuncdef(Python3Parser::FuncdefContext *ctx){
    std::string name = ctx->NAME()->getText();
    std::vector<std::string> params;
    if (auto tl = ctx->parameters()->typedargslist()){
        for (auto p : tl->tfpdef()) params.push_back(p->NAME()->getText());
    }
    functions[name] = Function{params, ctx->suite()};
    return Value{NoneType{}};
}

any EvalVisitor::visitFormat_string(Python3Parser::Format_stringContext *ctx){
    std::string res;
    auto lits = ctx->FORMAT_STRING_LITERAL();
    auto opens = ctx->OPEN_BRACE();
    size_t nExpr = ctx->testlist().size();
    // Build segments by token index: literals and expressions in original order
    struct Seg { int idx; bool isExpr; int pos; };
    std::vector<Seg> segs;
    segs.reserve(lits.size() + nExpr);
    for (size_t i=0;i<lits.size();++i){
        segs.push_back(Seg{(int)lits[i]->getSymbol()->getTokenIndex(), false, (int)i});
    }
    for (size_t i=0;i<nExpr;++i){
        segs.push_back(Seg{(int)opens[i]->getSymbol()->getTokenIndex(), true, (int)i});
    }
    std::sort(segs.begin(), segs.end(), [](const Seg&a, const Seg&b){ return a.idx < b.idx; });
    for (auto &s : segs){
        if (s.isExpr){
            auto v = any_cast<Value>(visit(ctx->testlist(s.pos)));
            res += toString(v);
        } else {
            res += lits[s.pos]->getText();
        }
    }
    return Value{res};
}

// var helpers
EvalVisitor::Value EvalVisitor::getVar(const std::string &name){
    if (!callstack.empty()){
        auto &frame = callstack.back();
        auto it = frame.locals.find(name);
        if (it!=frame.locals.end()) return it->second;
    }
    auto itg = globals.find(name);
    if (itg!=globals.end()) return itg->second;
    return Value{NoneType{}};
}
void EvalVisitor::setVar(const std::string &name, const Value &v, bool is_param){
    if (!callstack.empty() && is_param){
        callstack.back().locals[name] = v;
        return;
    }
    globals[name] = v;
}
