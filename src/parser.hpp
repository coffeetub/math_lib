/*
rules for the parser (your grammar, plus one addition: range)

---------- program and blocks ----------
program        -> statement* END_OF_INPUT
block          -> statement*                    // stops when it sees: end, else, elseif
terminator     -> ";" | "," | NEWLINE | END_OF_INPUT

---------- statements ----------
statement      -> if_stmt | while_stmt | for_stmt | function_def | simple_stmt
simple_stmt    -> ( assignment | return_stmt | expression ) terminator
return_stmt    -> "return" expression?
assignment     -> target "=" expression
target         -> IDENTIFIER ( "(" arguments ")" )?

if_stmt        -> "if" expression terminator block
                  ( "elseif" expression terminator block )*
                  ( "else" terminator block )?
                  "end"
while_stmt     -> "while" expression terminator block "end"
for_stmt       -> "for" IDENTIFIER "=" expression terminator block "end"
function_def   -> "function" outputs? IDENTIFIER "(" parameters? ")" terminator block "end"
outputs        -> IDENTIFIER "="
                | "[" ( IDENTIFIER ( "," IDENTIFIER )* )? "]" "="
parameters     -> IDENTIFIER ( "," IDENTIFIER )*

---------- expressions (lowest precedence first) ----------
expression     -> logical_or
logical_or     -> logical_and ( "||" logical_and )*
logical_and    -> comparison ( "&&" comparison )*
comparison     -> range ( ( "==" | "~=" | "<" | ">" | "<=" | ">=" ) range )*
range          -> additive ( ":" additive ( ":" additive )? )?        // ADDED: needed for "for i = 1:10"
additive       -> multiplicative ( ( "+" | "-" ) multiplicative )*
multiplicative -> unary ( ( "*" | "/" | ".*" | "./" ) unary )*
unary          -> ( "-" | "+" | "~" ) unary | power
power          -> postfix ( ( "^" | ".^" ) power_operand )*
power_operand  -> ( "-" | "+" | "~" ) power_operand | postfix
postfix        -> primary ( call | "'" | ".'" )*
call           -> "(" arguments? ")"
arguments      -> expression ( "," expression )*
primary        -> NUM | COMPLEX | STRING | IDENTIFIER | "(" expression ")"

---------- tree shapes (what the evaluator will see) ----------
Program      children: statements
Block        children: statements
Assign       children: [target, value]          print_result = false if ended with ';'
ExprStmt     children: [expression]             print_result = false if ended with ';'
Return       children: [] or [expression]
If           children: [cond, block, cond, block, ..., (else block)]   odd count => last is the else block
While        children: [cond, block]
For          children: [Identifier, range expression, block]
Function     value = function name, children: [Outputs, Params, Block]
Outputs      children: Identifier nodes
Params       children: Identifier nodes
Binary       value = operator text, children: [left, right]
Unary        value = operator text, children: [operand]
Transpose    value = "'" or ".'", children: [operand]
Range        children: [start, stop] or [start, step, stop]
Call         children: [callee, arg1, arg2, ...]   (indexing and calls look the same; the evaluator decides)
Number / Complex / String / Identifier: leaves, value = the token text

---------- token names this file assumes ----------
NUM COMPLEX STRING IDENTIFIER NEWLINE SEMICOLON COMMA END_OF_INPUT IF ELSEIF ELSE FOR WHILE FUNCTION
PLUS MINUS STAR SLASH DOT_STAR DOT_SLASH CARET DOT_CARET EQ_EQ NOT_EQ LT GT LE GE AND_AND OR_OR NOT
ASSIGN COLON LPAREN RPAREN LBRACKET RBRACKET TRANSPOSE DOT_TRANSPOSE RETURN END
*/
#pragma once
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "lexer.hpp"

using TT = TokenType;

enum class NodeKind {
    Program, Block,
    Number, Complex, String, Identifier,
    Binary, Unary, Transpose, Range, Call,
    Assign, ExprStmt, Return,
    If, While, For, Function, Outputs, Params
};

class node {
public:
    NodeKind kind;
    std::string value;
    std::vector<std::unique_ptr<node>> children;
    bool print_result = true;   

    node(NodeKind k, std::string v = "") : kind(k), value(std::move(v)) {}

    void add_child(std::unique_ptr<node> child) {
        children.push_back(std::move(child));
    }
};

using node_ptr = std::unique_ptr<node>;

class parser {
private:
    lexer lex;
    token current_token;


    void advance() { current_token = lex.get_token(); }

    bool check(TT t) const { return current_token.type == t; }

    bool match(TT t) {
        if (check(t)) { advance(); return true; }
        return false;
    }

    [[noreturn]] void error(const std::string& message) const {
        throw std::runtime_error("parse error: " + message + " (found '" + current_token.value + "')");
    }

    token expect(TT t, const std::string& message) {
        if (!check(t)) error(message);
        token tok = current_token;
        advance();
        return tok;
    }

    bool at_terminator() const {
        return check(TT::SEMICOLON) || check(TT::COMMA) || check(TT::NEWLINE) || check(TT::END_OF_INPUT);
    }

  
    void skip_terminators() {
        while (check(TT::SEMICOLON) || check(TT::COMMA) || check(TT::NEWLINE)) advance();
    }


    bool end_statement() {
        if (check(TT::SEMICOLON)) { advance(); return true; }
        if (check(TT::COMMA) || check(TT::NEWLINE)) { advance(); return false; }
        if (check(TT::END_OF_INPUT)) return false;
        error("expected ';', ',' or a newline to end the statement");
    }

    node_ptr make_binary(const std::string& op, node_ptr left, node_ptr right) {
        auto n = std::make_unique<node>(NodeKind::Binary, op);
        n->add_child(std::move(left));
        n->add_child(std::move(right));
        return n;
    }


    node_ptr parse_expression() { return parse_logical_or(); }

    node_ptr parse_logical_or() {
        node_ptr left = parse_logical_and();
        while (check(TT::OR_OR)) {
            std::string op = current_token.value;
            advance();
            node_ptr right = parse_logical_and();
            left = make_binary(op, std::move(left), std::move(right));
        }
        return left;
    }

    node_ptr parse_logical_and() {
        node_ptr left = parse_comparison();
        while (check(TT::AND_AND)) {
            std::string op = current_token.value;
            advance();
            node_ptr right = parse_comparison();
            left = make_binary(op, std::move(left), std::move(right));
        }
        return left;
    }

    bool at_comparison_op() const {
        return check(TT::EQ_EQ) || check(TT::NOT_EQ) || check(TT::LT) ||
               check(TT::GT) || check(TT::LE) || check(TT::GE);
    }

    node_ptr parse_comparison() {
        node_ptr left = parse_range();
        while (at_comparison_op()) {
            std::string op = current_token.value;
            advance();
            node_ptr right = parse_range();
            left = make_binary(op, std::move(left), std::move(right));
        }
        return left;
    }

    node_ptr parse_range() {
        node_ptr first = parse_additive();
        if (!check(TT::COLON)) return first;
        advance();
        node_ptr second = parse_additive();
        auto range = std::make_unique<node>(NodeKind::Range, ":");
        if (match(TT::COLON)) {
            node_ptr third = parse_additive();
          
            range->add_child(std::move(first));
            range->add_child(std::move(second));
            range->add_child(std::move(third));
        } else {
         
            range->add_child(std::move(first));
            range->add_child(std::move(second));
        }
        return range;
    }

    node_ptr parse_additive() {
        node_ptr left = parse_multiplicative();
        while (check(TT::PLUS) || check(TT::MINUS)) {
            std::string op = current_token.value;
            advance();
            node_ptr right = parse_multiplicative();
            left = make_binary(op, std::move(left), std::move(right));
        }
        return left;
    }

    node_ptr parse_multiplicative() {
        node_ptr left = parse_unary();
        while (check(TT::STAR) || check(TT::SLASH) || check(TT::DOT_STAR) || check(TT::DOT_SLASH)) {
            std::string op = current_token.value;
            advance();
            node_ptr right = parse_unary();
            left = make_binary(op, std::move(left), std::move(right));
        }
        return left;
    }

    bool at_prefix_op() const {
        return check(TT::MINUS) || check(TT::PLUS) || check(TT::NOT);
    }

    node_ptr parse_unary() {
        if (at_prefix_op()) {
            std::string op = current_token.value;
            advance();
            auto n = std::make_unique<node>(NodeKind::Unary, op);
            n->add_child(parse_unary());
            return n;
        }
        return parse_power();
    }


    node_ptr parse_power() {
        node_ptr left = parse_postfix();
        while (check(TT::CARET) || check(TT::DOT_CARET)) {
            std::string op = current_token.value;
            advance();
            node_ptr right = parse_power_operand();
            left = make_binary(op, std::move(left), std::move(right));
        }
        return left;
    }

    node_ptr parse_power_operand() {
        if (at_prefix_op()) {
            std::string op = current_token.value;
            advance();
            auto n = std::make_unique<node>(NodeKind::Unary, op);
            n->add_child(parse_power_operand());
            return n;
        }
        return parse_postfix();
    }

    node_ptr parse_postfix() {
        node_ptr n = parse_primary();
        while (true) {
            if (check(TT::LPAREN)) {
                advance();
                auto call = std::make_unique<node>(NodeKind::Call, "call");
                call->add_child(std::move(n));              
                if (!check(TT::RPAREN)) {
                    do {
                        call->add_child(parse_expression());
                    } while (match(TT::COMMA));
                }
                expect(TT::RPAREN, "expected ')' to close the argument list");
                n = std::move(call);
            }
            else if (check(TT::TRANSPOSE) || check(TT::DOT_TRANSPOSE)) {
                std::string op = current_token.value;
                advance();
                auto t = std::make_unique<node>(NodeKind::Transpose, op);
                t->add_child(std::move(n));
                n = std::move(t);
            }
            else {
                break;
            }
        }
        return n;
    }

    node_ptr parse_primary() {
        if (check(TT::NUM) || check(TT::COMPLEX) || check(TT::STRING) || check(TT::IDENTIFIER)) {
            NodeKind kind = NodeKind::Number;
            if (check(TT::COMPLEX)) kind = NodeKind::Complex;
            else if (check(TT::STRING)) kind = NodeKind::String;
            else if (check(TT::IDENTIFIER)) kind = NodeKind::Identifier;
            auto leaf = std::make_unique<node>(kind, current_token.value);
            advance();
            return leaf;
        }
        if (check(TT::LPAREN)) {
            advance();
            node_ptr inner = parse_expression();
            expect(TT::RPAREN, "expected ')'");
            return inner;
        }
        error("expected a number, a name or '('");
    }

    node_ptr parse_statement() {
        if (check(TT::IF))       return parse_if();
        if (check(TT::WHILE))    return parse_while();
        if (check(TT::FOR))      return parse_for();
        if (check(TT::FUNCTION)) return parse_function();
        return parse_simple_stmt();
    }

    node_ptr parse_block() {
        auto block = std::make_unique<node>(NodeKind::Block, "block");
        skip_terminators();
        while (!check(TT::END) && !check(TT::ELSE) && !check(TT::ELSEIF) && !check(TT::END_OF_INPUT)) {
            block->add_child(parse_statement());
            skip_terminators();
        }
        return block;
    }

    node_ptr parse_simple_stmt() {
        node_ptr stmt;

        if (check(TT::RETURN)) {
            advance();
            stmt = std::make_unique<node>(NodeKind::Return, "return");
            if (!at_terminator()) stmt->add_child(parse_expression());
        }
        else {
            node_ptr expr = parse_expression();
            if (check(TT::ASSIGN)) {
                bool is_name = expr->kind == NodeKind::Identifier;
                bool is_indexed_name = expr->kind == NodeKind::Call &&
                                       expr->children[0]->kind == NodeKind::Identifier;
                if (!is_name && !is_indexed_name) error("left side of '=' must be a name or an indexed name");
                advance();
                node_ptr value = parse_expression();
                stmt = std::make_unique<node>(NodeKind::Assign, "=");
                stmt->add_child(std::move(expr));
                stmt->add_child(std::move(value));
            }
            else {
                stmt = std::make_unique<node>(NodeKind::ExprStmt, "expr");
                stmt->add_child(std::move(expr));
            }
        }

        bool suppressed = end_statement();
        stmt->print_result = !suppressed;
        return stmt;
    }

    node_ptr parse_if() {
        expect(TT::IF, "expected 'if'");
        auto n = std::make_unique<node>(NodeKind::If, "if");
        n->add_child(parse_expression());
        end_statement();
        n->add_child(parse_block());
        while (check(TT::ELSEIF)) {
            advance();
            n->add_child(parse_expression());
            end_statement();
            n->add_child(parse_block());
        }
        if (check(TT::ELSE)) {
            advance();
            end_statement();
            n->add_child(parse_block());
        }
        expect(TT::END, "missing 'end' for 'if'");
        return n;
    }

    node_ptr parse_while() {
        expect(TT::WHILE, "expected 'while'");
        auto n = std::make_unique<node>(NodeKind::While, "while");
        n->add_child(parse_expression());
        end_statement();
        n->add_child(parse_block());
        expect(TT::END, "missing 'end' for 'while'");
        return n;
    }

    node_ptr parse_for() {
        expect(TT::FOR, "expected 'for'");
        auto n = std::make_unique<node>(NodeKind::For, "for");
        token var = expect(TT::IDENTIFIER, "expected a loop variable name after 'for'");
        n->add_child(std::make_unique<node>(NodeKind::Identifier, var.value));
        expect(TT::ASSIGN, "expected '=' after the loop variable");
        n->add_child(parse_expression());
        end_statement();
        n->add_child(parse_block());
        expect(TT::END, "missing 'end' for 'for'");
        return n;
    }

    node_ptr parse_function() {
        expect(TT::FUNCTION, "expected 'function'");
        auto outputs = std::make_unique<node>(NodeKind::Outputs, "outputs");
        auto params = std::make_unique<node>(NodeKind::Params, "params");
        std::string name;

        if (check(TT::LBRACKET)) {
            advance();
            if (!check(TT::RBRACKET)) {
                do {
                    token out = expect(TT::IDENTIFIER, "expected an output name");
                    outputs->add_child(std::make_unique<node>(NodeKind::Identifier, out.value));
                } while (match(TT::COMMA));
            }
            expect(TT::RBRACKET, "expected ']' after the output list");
            expect(TT::ASSIGN, "expected '=' after the output list");
            name = expect(TT::IDENTIFIER, "expected the function name").value;
        }
        else {
            token first = expect(TT::IDENTIFIER, "expected the function name");
            if (match(TT::ASSIGN)) {
                outputs->add_child(std::make_unique<node>(NodeKind::Identifier, first.value));
                name = expect(TT::IDENTIFIER, "expected the function name").value;
            }
            else {
                name = first.value;
            }
        }

        expect(TT::LPAREN, "expected '(' after the function name");
        if (!check(TT::RPAREN)) {
            do {
                token p = expect(TT::IDENTIFIER, "expected a parameter name");
                params->add_child(std::make_unique<node>(NodeKind::Identifier, p.value));
            } while (match(TT::COMMA));
        }
        expect(TT::RPAREN, "expected ')' after the parameters");
        end_statement();

        auto fn = std::make_unique<node>(NodeKind::Function, name);
        fn->add_child(std::move(outputs));
        fn->add_child(std::move(params));
        fn->add_child(parse_block());
        expect(TT::END, "missing 'end' for 'function'");
        return fn;
    }

public:
    parser(const std::string& input) : lex(input) {
        advance();   
    }

    
    node_ptr parse() {
        auto root = std::make_unique<node>(NodeKind::Program, "program");
        skip_terminators();
        while (!check(TT::END_OF_INPUT)) {
            root->add_child(parse_statement());
            skip_terminators();
        }
        return root;
    }
};


inline const char* kind_name(NodeKind k) {
    switch (k) {
        case NodeKind::Program:    return "Program";
        case NodeKind::Block:      return "Block";
        case NodeKind::Number:     return "Number";
        case NodeKind::Complex:    return "Complex";
        case NodeKind::String:     return "String";
        case NodeKind::Identifier: return "Identifier";
        case NodeKind::Binary:     return "Binary";
        case NodeKind::Unary:      return "Unary";
        case NodeKind::Transpose:  return "Transpose";
        case NodeKind::Range:      return "Range";
        case NodeKind::Call:       return "Call";
        case NodeKind::Assign:     return "Assign";
        case NodeKind::ExprStmt:   return "ExprStmt";
        case NodeKind::Return:     return "Return";
        case NodeKind::If:         return "If";
        case NodeKind::While:      return "While";
        case NodeKind::For:        return "For";
        case NodeKind::Function:   return "Function";
        case NodeKind::Outputs:    return "Outputs";
        case NodeKind::Params:     return "Params";
    }
    return "?";
}


inline void print_tree(const node& n, int depth = 0) {
    std::cout << std::string(depth * 2, ' ') << kind_name(n.kind);
    if (!n.value.empty() && n.kind != NodeKind::Block) std::cout << " " << n.value;
    if ((n.kind == NodeKind::Assign || n.kind == NodeKind::ExprStmt) && !n.print_result) std::cout << "  (silent)";
    std::cout << "\n";
    for (const auto& child : n.children) print_tree(*child, depth + 1);
}

