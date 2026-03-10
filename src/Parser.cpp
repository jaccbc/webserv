#include "../includes/Parser.hpp"

#include <fstream>
#include <stdexcept>
#include <cctype>   // std::isspace
#include <cstdlib>  // std::strtol
#include <cerrno>   // errno, ERANGE
#include <climits>  // LONG_MIN, LONG_MAX

// =====================
// Canonical form
// =====================

Parser::Parser()
    : tokens(), pos(0)
{
}

Parser::Parser(const Parser &other)
    : tokens(other.tokens), pos(other.pos)
{
}

Parser::~Parser()
{
}

Parser &Parser::operator=(const Parser &other)
{
    if (this != &other)
    {
        tokens = other.tokens;
        pos    = other.pos;
    }
    return *this;
}

// =====================
// Tokenizer
// =====================
//
// Rules:
// - Whitespace is ignored (splits tokens).
// - '{', '}', ';' are always separate tokens, even if glued (e.g. "server{hello}").
// - '#' starts a comment: ignore '#' and everything after it on that line.
//
void Parser::tokenizer(const std::string &filename)
{
    tokens.clear();
    pos = 0;

    std::ifstream in(filename.c_str());
    if (!in.is_open())
        throw std::runtime_error("Failed to open config file: " + filename);

    std::string line;
    while (std::getline(in, line))
    {
        std::size_t i   = 0;
        std::size_t len = line.size();
        std::string current;

        while (i < len)
        {
            char c = line[i];

            // Comment: ignore the rest of the line
            if (c == '#')
            {
                if (!current.empty())
                {
                    tokens.push_back(current);
                    current.clear();
                }
                break; // skip rest of this line
            }

            // Whitespace: end of current token
            if (std::isspace(static_cast<unsigned char>(c)))
            {
                if (!current.empty())
                {
                    tokens.push_back(current);
                    current.clear();
                }
                ++i;
                continue;
            }

            // Special single-character tokens: { } ;
            if (c == '{' || c == '}' || c == ';')
            {
                if (!current.empty())
                {
                    tokens.push_back(current);
                    current.clear();
                }

                std::string sym(1, c);
                tokens.push_back(sym);
                ++i;
                continue;
            }

            // Normal character: accumulate into current token
            current += c;
            ++i;
        }

        // End of line: flush current token if any
        if (!current.empty())
        {
            tokens.push_back(current);
            current.clear();
        }
    }
}

// =====================
// Debug
// =====================

void Parser::debugPrintTokens() const
{
    std::cout << "=== TOKENS ===" << std::endl;
    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        std::cout << "[" << i << "] " << tokens[i] << std::endl;
    }
    std::cout << "===============" << std::endl;
}

// =====================
// Cursor helpers
// =====================

bool Parser::hasMore() const
{
    return pos < tokens.size();
}

std::string Parser::peek() const
{
    if (pos >= tokens.size())
        throw std::runtime_error("Unexpected end of tokens during peek()");
    return tokens[pos];
}

std::string Parser::next()
{
    if (pos >= tokens.size())
        throw std::runtime_error("Unexpected end of tokens during next()");
    return tokens[pos++]; // consume: return current, then advance pos
}

void Parser::expect(const std::string &t)
{
    if (!hasMore())
        throw std::runtime_error("Unexpected end of tokens, expected: " + t);

    if (tokens[pos] != t)
    {
        throw std::runtime_error(
            "Expected token '" + t + "' but found '" + tokens[pos] + "'"
        );
    }

    ++pos; // consume the expected token
}

bool Parser::check(const std::string &t)
{
    if (hasMore() && tokens[pos] == t)
    {
        ++pos; // consume it
        return true;
    }
    return false;
}

// =====================
// Numeric helper (strtol)
// =====================

long Parser::parseLong(const std::string &s, long min, long max, const std::string &what)
{
    if (s.empty())
        throw std::runtime_error("Invalid " + what + " (empty)");

    errno = 0;
    char *endptr = NULL;
    const char *cstr = s.c_str();
    long value = std::strtol(cstr, &endptr, 10);

    if (endptr == cstr || *endptr != '\0')
        throw std::runtime_error("Invalid " + what + " (not a pure integer): " + s);

    if (errno == ERANGE || value < min || value > max)
        throw std::runtime_error("Invalid " + what + " (out of range): " + s);

    return value;
}

// Only "port" (no ip:port). Range 1–65535.
int Parser::parsePort(const std::string &token)
{
    long port = parseLong(token, 1, 65535, "port");
    return static_cast<int>(port);
}

// checks if path exists, is regular file, and executable
static bool isExecutableFile(const std::string& path) {
    struct stat st;

    if (path.empty())
        return false;
    if (stat(path.c_str(), &st) != 0)
        return false;
    if (!S_ISREG(st.st_mode))
        return false;
    if (access(path.c_str(), X_OK) != 0)
        return false;
    return true;
}


// =====================
// High-level parsing
// =====================

std::vector<ServerConfig> Parser::parseServers()
{
    std::vector<ServerConfig> servers;
    pos = 0;

    while (hasMore())
    {
        std::string tok = peek();
        if (tok != "server")
            throw std::runtime_error("Expected 'server' at top level, found: " + tok);

        servers.push_back(parseSingleServer());
    }

    return servers;
}

// =====================
// Server-level parsing
// =====================

ServerConfig Parser::parseSingleServer()
{
    ServerConfig cfg; // defaults set by constructor

    expect("server");
    expect("{");

    bool closed = false; // did we see the closing '}' for this server?

    while (hasMore())
    {
        std::string tok = peek();

        if (tok == "}")
        {
            next();        // consume '}'
            closed = true;
            break;
        }
        else if (tok == "location")
        {
            LocationConfig loc = parseLocation();
            cfg.locations.push_back(loc);
        }
        else
        {
            parseServerDirective(cfg);
        }
    }

    if (!closed)
        throw std::runtime_error("Unexpected end of file: missing '}' to close server block");

    return cfg;
}

void Parser::parseServerDirective(ServerConfig &cfg)
{
    std::string tok = peek();

    if (tok == "listen")
    {
        // sentinel: port = -1 means "not set yet"
        if (cfg.port != -1)
            throw std::runtime_error("Duplicate 'listen' directive in server block");

        next(); // "listen"
        if (!hasMore())
            throw std::runtime_error("listen directive without value");

        std::string v = next();
        cfg.port = parsePort(v);
        expect(";");
    }
    else if (tok == "host")
    {
        if (!cfg.host.empty())
            throw std::runtime_error("Duplicate 'host' directive in server block");

        next(); // "host"
        if (!hasMore())
            throw std::runtime_error("host directive without value");

        cfg.host = next();
        expect(";");
    }
    else if (tok == "root")
    {
        if (!cfg.root.empty())
            throw std::runtime_error("Duplicate 'root' directive in server block");

        next(); // "root"
        if (!hasMore())
            throw std::runtime_error("root directive without value");

        cfg.root = next();
        expect(";");
    }
    else if (tok == "server_name")
    {
        if (!cfg.server_name.empty())
            throw std::runtime_error("Duplicate 'server_name' directive in server block");

        next(); // "server_name"
        if (!hasMore())
            throw std::runtime_error("server_name directive without value");

        cfg.server_name = next();
        expect(";");
    }
    else if (tok == "index")
    {
        if (!cfg.index.empty())
            throw std::runtime_error("Duplicate 'index' directive in server block");

        next(); // "index"
        if (!hasMore())
            throw std::runtime_error("index directive without value");

        cfg.index = next(); // server-wide default index
        expect(";");
    }
    else if (tok == "autoindex")
    {
        if (cfg.autoindex != -1)
            throw std::runtime_error("Duplicate 'autoindex' directive in server block");

        next(); // "autoindex"
        if (!hasMore())
            throw std::runtime_error("autoindex directive without value");

        std::string v = next();
        if (v == "on")
            cfg.autoindex = 1;
        else if (v == "off")
            cfg.autoindex = 0;
        else
            throw std::runtime_error("autoindex must be 'on' or 'off'");
        expect(";");
    }
    else if (tok == "allow_methods")
    {
        if (!cfg.allow_methods.empty())
            throw std::runtime_error("Duplicate 'allow_methods' directive in server block");

        next(); // "allow_methods"
        cfg.allow_methods.clear();

        // collect until ';'
        while (hasMore())
        {
            std::string m = next();
            if (m == ";")
                break;
            cfg.allow_methods.push_back(m);
        }
    }
    else if (tok == "client_max_body_size")
    {
        if (cfg.client_max_body_size != -1)
            throw std::runtime_error("Duplicate 'client_max_body_size' directive in server block");

        next();
        if (!hasMore())
            throw std::runtime_error("client_max_body_size without value");

        std::string v = next();
        long body = parseLong(v, 0, LONG_MAX, "client_max_body_size");
        cfg.client_max_body_size = body;
        expect(";");
    }
    else if (tok == "error_page")
    {
        // multiple allowed
        next(); // "error_page"
        if (!hasMore())
            throw std::runtime_error("error_page without code");

        std::string code_str = next();
        long code = parseLong(code_str, 100, 599, "HTTP status code");

        if (!hasMore())
            throw std::runtime_error("error_page without path");
        std::string path = next();

        cfg.error_pages[static_cast<int>(code)] = path;
        expect(";");
    }
    else
    {
        // Strict: unknown directive is an error
        throw std::runtime_error("Unknown directive in server block: " + tok);
    }
}

// =====================
// Location-level parsing
// =====================

LocationConfig Parser::parseLocation()
{
    LocationConfig loc;

    expect("location");

    if (!hasMore())
        throw std::runtime_error("Incomplete location directive (missing path)");

    loc.path = next(); // e.g., "/", "/tours", "/cgi-bin"

    expect("{");

    bool closed = false; // did we see the closing '}' for this location?

    while (hasMore())
    {
        std::string tok = peek();

        if (tok == "}")
        {
            next();        // consume '}'
            closed = true;
            break;
        }

        parseLocationDirective(loc);
    }

	if (!closed)
        throw std::runtime_error("Unexpected end of file: missing '}' to close location block");

	if (!loc.cgi_ext.empty() || !loc.cgi_path.empty())
	{
    	if (loc.cgi_ext.empty())
    		throw std::runtime_error("Location " + loc.path + ": missing 'cgi_extension' for provided 'cgi_path'");

		else if (loc.cgi_path.empty())
			throw std::runtime_error("Location " + loc.path + ": missing 'cgi_path' for provided 'cgi_extension'");

		else if (loc.cgi_ext.size() != loc.cgi_path.size())
			throw std::runtime_error("Location " + loc.path + ": 'cgi_extension' and 'cgi_path' must have the same number of entries");

		for (std::size_t i = 0; i < loc.cgi_ext.size(); ++i)
    	{
			if (loc.cgi_ext[i].empty() || loc.cgi_ext[i][0] != '.')
				throw std::runtime_error("Location " + loc.path + ": cgi_extension entries must start with '.' (example: .py)");
					
        	for (std::size_t j = 0; j < i; ++j)
        	{
				if (loc.cgi_ext[i] == loc.cgi_ext[j])
					throw std::runtime_error("Location " + loc.path + ": duplicate entry in 'cgi_extension': " + loc.cgi_ext[i]);
        	}
		}
	}
	
    return loc;
}

void Parser::parseLocationDirective(LocationConfig &loc)
{
    std::string tok = peek();

    if (tok == "root")
    {
        if (!loc.root.empty())
            throw std::runtime_error("Duplicate 'root' directive in location block");

        next(); // "root"
        if (!hasMore())
            throw std::runtime_error("location root without value");

        loc.root = next();
        expect(";");
    }
    else if (tok == "index")
    {
        if (!loc.index.empty())
            throw std::runtime_error("Duplicate 'index' directive in location block");

        next(); // "index"
        if (!hasMore())
            throw std::runtime_error("location index without value");

        loc.index = next();
        expect(";");
    }
    else if (tok == "autoindex")
    {
        if (loc.autoindex != -1)
            throw std::runtime_error("Duplicate 'autoindex' directive in location block");

        next(); // "autoindex"
        if (!hasMore())
            throw std::runtime_error("autoindex directive without value");

        std::string v = next();
        if (v == "on")
            loc.autoindex = 1;
        else if (v == "off")
            loc.autoindex = 0;
        else
            throw std::runtime_error("autoindex must be 'on' or 'off'");
        expect(";");
    }
    else if (tok == "allow_methods")
    {
        if (!loc.allow_methods.empty())
            throw std::runtime_error("Duplicate 'allow_methods' directive in location block");

        next(); // "allow_methods"
        loc.allow_methods.clear();

        // collect until ';'
        while (hasMore())
        {
            std::string m = next();
            if (m == ";")
                break;
            loc.allow_methods.push_back(m);
        }
    }
    else if (tok == "client_max_body_size")
    {
        if (loc.client_max_body_size != -1)
            throw std::runtime_error("Duplicate 'client_max_body_size' directive in location block");

        next();
        if (!hasMore())
            throw std::runtime_error("client_max_body_size without value");

        std::string v = next();
        long body = parseLong(v, 0, LONG_MAX, "client_max_body_size");
        loc.client_max_body_size = body;
        expect(";");
    }
    else if (tok == "redirect")
    {
        // At most one `redirect` per location
        if (!loc.redirect.empty())
            throw std::runtime_error("Duplicate 'redirect' directive in location block");

        next(); // "redirect"
        if (!hasMore())
            throw std::runtime_error("redirect directive without value");

        loc.redirect = next();
        expect(";");
    }
    else if (tok == "upload_to")
    {
        if (!loc.upload_to.empty())
            throw std::runtime_error("Duplicate 'upload_to' directive in location block");

        next(); // "upload_to"
        if (!hasMore())
            throw std::runtime_error("upload_to directive without value");

        loc.upload_to = next();
        expect(";");
    }
    else if (tok == "cgi_path")
    {
        // At most one cgi_path directive; multiple values allowed in that directive
        if (!loc.cgi_path.empty())
            throw std::runtime_error("Duplicate 'cgi_path' directive in location block");

        next(); // "cgi_path"
        while (hasMore())
        {
            std::string v = next();
            if (v == ";")
                break;
             if (!isExecutableFile(v))
                throw std::runtime_error("cgi_path directive must list executable files only");
            loc.cgi_path.push_back(v);
        }
		if (loc.cgi_path.empty())
			throw std::runtime_error("cgi_path directive must list at least one executable before ';'");
    }
    else if (tok == "cgi_extension")
    {
        // At most one cgi_extension directive; multiple extensions allowed
        if (!loc.cgi_ext.empty())
            throw std::runtime_error("Duplicate 'cgi_extension' directive in location block");

        next(); // "cgi_extension"
        while (hasMore())
        {
            std::string v = next();
            if (v == ";")
                break;
            loc.cgi_ext.push_back(v);
        }
		if (loc.cgi_ext.empty())
			throw std::runtime_error("cgi_extension directive must list at least one extension before ';'");
    }
    else
    {
        // Strict: unknown directive is an error
        throw std::runtime_error("Unknown directive in location block: " + tok);
    }
}
