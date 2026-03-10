#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <string>
#include <vector>
#include <map>

// One `location /path { ... }`
struct LocationConfig {
    std::string                 path;       // e.g. "/cgi-bin"

    // Overrideable / inheritable stuff (sentinels):
    // root: ""      -> no override, use server.root
    // index: ""     -> no override, use server.index or global fallback
    // autoindex: -1 -> no override; 0 -> off; 1 -> on
    // allow_methods: empty -> no override, use server.allow_methods or fallback
    std::string                 root;
    std::string                 index;
    int                         autoindex;      // -1 unset, 0 off, 1 on
    std::vector<std::string>    allow_methods;
    long                        client_max_body_size; // -1 unset, >=0 bytes

    // Location-only directives
    std::string                 redirect;       // for `return`
    std::string                 upload_to;      // upload directory for this location
    std::vector<std::string>    cgi_path;       // e.g. ["/usr/bin/python3", "/bin/bash"]
    std::vector<std::string>    cgi_ext;        // e.g. [".py", ".sh"]

    LocationConfig()
        : path("/")
        , root("")
        , index("")
        , autoindex(-1)
        , allow_methods()
        , client_max_body_size(-1)
        , redirect("")
        , upload_to("")
        , cgi_path()
        , cgi_ext()
    {}
};

// One `server { ... }`
struct ServerConfig {
    // Sentinels:
    // host: ""  -> not set in config, default later to "127.0.0.1"
    // port: -1  -> no listen yet (error if still -1 after parsing)
    std::string                 host;               // IP to bind
    int                         port;               // port to listen on

    // root: "" -> missing, must be set in config (mandatory)
    std::string                 root;               // server-wide root
    std::string                 server_name;        // hostname

    // Server-wide defaults (overrideable in locations).
    // index: ""      -> no default; location or global fallback
    // autoindex: -1  -> no default; 0 off; 1 on
    // allow_methods: empty -> no default; location or global fallback
    // client_max_body_size: -1 -> no default; >=0 -> bytes
    std::string                 index;
    int                         autoindex;          // -1 unset, 0 off, 1 on
    std::vector<std::string>    allow_methods;
    long                        client_max_body_size;

    std::map<int, std::string>  error_pages;        // server default error pages
    std::vector<LocationConfig> locations;          // locations for this server

    ServerConfig()
        : host("")
        , port(-1)
        , root("")
        , server_name("")
        , index("")
        , autoindex(-1)
        , allow_methods()
        , client_max_body_size(-1)
        , error_pages()
        , locations()
    {}
};

class Config {
public:
    // Canonical form
    Config();
    Config(const Config &other);
    Config &operator=(const Config &other);
    ~Config();

    // Static parser
    static std::vector<ServerConfig> parseFile(const std::string &path);
};

// Debug helper for printing parsed configuration
void debugPrintServers(const std::vector<ServerConfig> &servers);
// finds the location config for the request URI
const LocationConfig* findLocation(ServerConfig const&, std::string const&);

#endif // CONFIG_HPP
