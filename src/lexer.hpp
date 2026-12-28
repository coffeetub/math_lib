
#pragma once
/*
lexer code for the parser it uses a simple state machine to tokenize the input string into tokens defined in TokenType enum.
The lexer recognizes numbers, complex numbers, strings, identifiers, keywords, operators, and punctuation.
*/

#include <cctype>
#include <string>
#include <unordered_map>

enum class TokenType {
    // Literals and names
    NUM,
    COMPLEX,
    STRING,
    IDENTIFIER,

    // Keywords
    IF, ELSEIF, ELSE, END,
    FOR, WHILE, BREAK, CONTINUE, RETURN,
    FUNCTION, SWITCH, CASE, OTHERWISE,
    TRY, CATCH, GLOBAL, PERSISTENT,

    // Arithmetic operators
    PLUS, MINUS, STAR, SLASH, BACKSLASH, CARET,
    DOT_STAR, DOT_SLASH, DOT_BACKSLASH, DOT_CARET,
    TRANSPOSE, DOT_TRANSPOSE,

    // Comparison
    EQ, NE, LT, LE, GT, GE,

    // Logical
    AND, OR, NOT, AND_AND, OR_OR,

    // Assignment
    ASSIGN,

    // Brackets and punctuation
    LPAREN, RPAREN,
    LBRACKET, RBRACKET,
    LBRACE, RBRACE,
    COMMA, SEMICOLON, COLON, DOT, AT,

    // Special
    NEWLINE,
    END_OF_INPUT,
    INVALID,
    program,
};

struct token{
    TokenType type;
    std::string value;
};

//keywords
static const std::unordered_map<std::string, TokenType> keywords = {
    {"if", TokenType::IF},
    {"elseif", TokenType::ELSEIF},
    {"else", TokenType::ELSE},
    {"end", TokenType::END},
    {"for", TokenType::FOR},
    {"while", TokenType::WHILE},
    {"break", TokenType::BREAK},
    {"continue", TokenType::CONTINUE},
    {"return", TokenType::RETURN},
    {"function", TokenType::FUNCTION},
    {"switch", TokenType::SWITCH},
    {"case", TokenType::CASE},
    {"otherwise", TokenType::OTHERWISE},
    {"try", TokenType::TRY},
    {"catch", TokenType::CATCH},
    {"global", TokenType::GLOBAL},
    {"persistent", TokenType::PERSISTENT},
};

class lexer {
private:
    std::string input;
    size_t pos = 0;
    token make_token(TokenType type, const std::string& value) {
        return token{type, value};
    }

public:
    lexer(const std::string& input_string) : input(input_string) {}

    token getToken() {
        // skip whitespace (not '\n', it is a token)
        while(pos < input.size() &&
              (input[pos] == ' ' || input[pos] == '\t' || input[pos] == '\r')) {
            pos++;
        }
        // handle empty input
        if(pos >= input.size()) {
            return make_token(TokenType::END_OF_INPUT, "");
        }
        //newline
        if(input[pos] == '\n') {
            pos++;
            return make_token(TokenType::NEWLINE, "\n");
        }
        // Check for numbers and complex numbers
        if(isdigit(static_cast<unsigned char>(input[pos])) ||
           (input[pos] == '.' && isdigit(static_cast<unsigned char>(input[pos+1])))) {
            size_t begin = pos;
            while(pos < input.size() && isdigit(static_cast<unsigned char>(input[pos]))) {
                pos++;
            }
            // fraction part, only if a digit follows the dot (so 3.*x stays 3 .* x)
            if(pos < input.size() && input[pos] == '.' &&
               isdigit(static_cast<unsigned char>(input[pos+1]))) {
                pos++;
                while(pos < input.size() && isdigit(static_cast<unsigned char>(input[pos]))) {
                    pos++;
                }
            }
            // exponent part, only if it is a real exponent (1e-3, 2E5)
            if(pos < input.size() && (input[pos] == 'e' || input[pos] == 'E')) {
                size_t k = pos + 1;
                if(input[k] == '+' || input[k] == '-') {
                    k++;
                }
                if(isdigit(static_cast<unsigned char>(input[k]))) {
                    pos = k;
                    while(pos < input.size() && isdigit(static_cast<unsigned char>(input[pos]))) {
                        pos++;
                    }
                }
            }
            // imaginary suffix
            if(pos < input.size() && (input[pos] == 'i' || input[pos] == 'j')) {
                pos++;
                return make_token(TokenType::COMPLEX, input.substr(begin, pos - begin));
            }
            else {
                return make_token(TokenType::NUM, input.substr(begin, pos - begin));
            }
        }
        //assignment operator and comparison operators
        if(input[pos] == '=') {
            if(input[pos+1] == '=') {
                pos += 2;
                return make_token(TokenType::EQ, "==");
            }
            else {
                pos++;
                return make_token(TokenType::ASSIGN, "=");
            }
        }
        if(input[pos] == '!') {
            if(input[pos+1] == '=') {
                pos += 2;
                return make_token(TokenType::NE, "!=");
            }
        }
        if(input[pos] == '<') {
            if(input[pos+1] == '=') {              
                pos += 2;
                return make_token(TokenType::LE, "<=");
            }
            else {
                pos++;
                return make_token(TokenType::LT, "<");
            }
        }
        if(input[pos] == '>') {
            if(input[pos+1] == '=') {
                pos += 2;
                return make_token(TokenType::GE, ">=");
            }
            else {
                pos++;
                return make_token(TokenType::GT, ">");
            }
        }
        //logical operators
        if(input[pos] == '&') {
            if(input[pos+1] == '&') {  
                pos += 2;
                return make_token(TokenType::AND_AND, "&&");
            }
            else {
                pos++;
                return make_token(TokenType::AND, "&");
            }
        }
        if(input[pos] == '|') {
            if(input[pos+1] == '|') {
                pos += 2;
                return make_token(TokenType::OR_OR, "||");
            }
            else {
                pos++;
                return make_token(TokenType::OR, "|");
            }
        }
        if(input[pos] == '~') {
            if(input[pos+1] == '=') {
                pos += 2;
                return make_token(TokenType::NE, "~=");
            }
            pos++;
            return make_token(TokenType::NOT, "~");
        }
        //operators
        if(input[pos] == '+') {
            pos++;
            return make_token(TokenType::PLUS, "+");
        }
        if(input[pos] == '-') {
            pos++;              
            return make_token(TokenType::MINUS, "-");
        }
        if(input[pos] == '*') {
            pos++;
            return make_token(TokenType::STAR, "*");
        }
        if(input[pos] == '/') {
            pos++;
            return make_token(TokenType::SLASH, "/");
        }
        if(input[pos] == '\\') {
            pos++;
            return make_token(TokenType::BACKSLASH, "\\");
        }
        if(input[pos] == '^') {
            pos++;
            return make_token(TokenType::CARET, "^");
        }       
        if(input[pos] == '\'') {
            pos++;
            return make_token(TokenType::TRANSPOSE, "'");
        }
        //string and identifiers
        if(input[pos] == '"') {
            size_t start = pos + 1;
            size_t end = input.find('"', start);
            if(end != std::string::npos) {
                std::string str_value = input.substr(start, end - start);
                pos = end + 1;
                return make_token(TokenType::STRING, str_value);
            }
            // unterminated string
            pos++;
            return make_token(TokenType::INVALID, "\"");
        }
        if(isalpha(static_cast<unsigned char>(input[pos])) || input[pos] == '_') {
            size_t start = pos;
            while(pos < input.size() &&
                  (isalnum(static_cast<unsigned char>(input[pos])) || input[pos] == '_')) {
                pos++;
            }
            std::string identifier = input.substr(start, pos - start);
            
            auto it = keywords.find(identifier);
            if(it != keywords.end()) {
                return make_token(it->second, identifier);
            }
            return make_token(TokenType::IDENTIFIER, identifier);
        }   
        //parentheses and punctuations
        if(input[pos] == '(') {
            pos++;
            return make_token(TokenType::LPAREN, "(");
        }
        if(input[pos] == ')') {
            pos++;
            return make_token(TokenType::RPAREN, ")");
        }
        if(input[pos] == '[') {
            pos++;
            return make_token(TokenType::LBRACKET, "[");
        }
        if(input[pos] == ']') {
            pos++;
            return make_token(TokenType::RBRACKET, "]");
        }
        if(input[pos] == '{') {
            pos++;
            return make_token(TokenType::LBRACE, "{");
        }
        if(input[pos] == '}') {
            pos++;
            return make_token(TokenType::RBRACE, "}");
        }
        if(input[pos] == ',') {
            pos++;
            return make_token(TokenType::COMMA, ",");
        }
        if(input[pos] == ';') {
            pos++;
            return make_token(TokenType::SEMICOLON, ";");
        }
        if(input[pos] == ':') {
            pos++;
            return make_token(TokenType::COLON, ":");
        }
        if(input[pos] == '.') {
            if(input[pos+1] == '*') {
                pos += 2;
                return make_token(TokenType::DOT_STAR, ".*");
            }
            else if(input[pos+1] == '/') {
                pos += 2;
                return make_token(TokenType::DOT_SLASH, "./");
            }
            else if(input[pos+1] == '\\') {
                pos += 2;
                return make_token(TokenType::DOT_BACKSLASH, ".\\");
            }
            else if(input[pos+1] == '^') {
                pos += 2;
                return make_token(TokenType::DOT_CARET, ".^");
            }
            else if(input[pos+1] == '\'') {
                pos += 2;
                return make_token(TokenType::DOT_TRANSPOSE, ".'");
            }
            else {
                pos++;
                return make_token(TokenType::DOT, ".");
            }
        }
        if(input[pos] == '@') {
            pos++;
            return make_token(TokenType::AT, "@");
        }
        // anything not handled: consume it so a loop always moves forward
        std::string bad(1, input[pos]);
        pos++;
        return make_token(TokenType::INVALID, bad);
    }
};

