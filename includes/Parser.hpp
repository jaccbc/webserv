#ifndef PARSER_HPP
#define PARSER_HPP

#include <vector>
#include <string>
#include <iostream>
#include <sys/stat.h>
#include <unistd.h>

#include "Config.hpp"

class Parser
{
private:
    std::vector<std::string> tokens;
    std::size_t              pos;

public:
    // Canonical form
    Parser();
    Parser(const Parser &other);
    ~Parser();
    Parser &operator=(const Parser &other);

    // Tokenization: read file and fill `tokens`
    void tokenizer(const std::string &filename);

    // Debug helper
    void debugPrintTokens() const;

    // Cursor / parsing helpers
    bool        hasMore() const;
    std::string peek() const;
    std::string next();
    void        expect(const std::string &t);
    bool        check(const std::string &t);

    // High-level parsing
    std::vector<ServerConfig> parseServers();

private:
    // Server-level parsing
    ServerConfig parseSingleServer();
    void         parseServerDirective(ServerConfig &cfg);

    int          parsePort(const std::string &token);

    // Location-level parsing
    LocationConfig parseLocation();
    void           parseLocationDirective(LocationConfig &loc);

    // Numeric helper based on strtol
    long parseLong(const std::string &s, long min, long max, const std::string &what);
};

#endif // PARSER_HPP
