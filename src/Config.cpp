#include "../includes/Config.hpp"
#include "../includes/Parser.hpp"

#include <iostream>
#include <stdexcept>

// =============================
//     Canonical Form
// =============================

Config::Config()
{
}

Config::Config(const Config &other)
{
    (void)other;
}

Config &Config::operator=(const Config &other)
{
    if (this != &other)
    {
        // no member state to copy right now
        (void)other;
    }
    return *this;
}

Config::~Config()
{
}

// =============================
//       Static parseFile
// =============================

std::vector<ServerConfig> Config::parseFile(const std::string &path)
{
    Parser parser;
    parser.tokenizer(path);
	//parser.debugPrintTokens();
    std::vector<ServerConfig> servers = parser.parseServers();

    // Post-parse validation + apply defaults
    for (std::size_t i = 0; i < servers.size(); ++i)
    {
        ServerConfig &s = servers[i];

        // listen / port: mandatory
        if (s.port < 0)
            throw std::runtime_error("Config error: server block missing mandatory 'listen' directive");
			
		for (std::size_t j = 0; j < servers.size(); j++)
		{
			if (j == i)
				continue;
			if (s.port == servers[j].port)
				throw std::runtime_error("Config error: repeated port on different server on 'listen' directive");
		}
        // root: mandatory
        if (s.root.empty())
            throw std::runtime_error("Config error: server block missing mandatory 'root' directive");
    }

    return servers;
}

// helper function to return pointer to the best matching location or NULL
// may be moved to another file later
const LocationConfig* findLocation(ServerConfig const& cfg, std::string const& uri) {
  const LocationConfig* best = NULL;
  std::size_t best_len = 0;
  for (std::size_t i = 0; i < cfg.locations.size(); ++i) {
    std::string const& path = cfg.locations[i].path;
    if (uri.compare(0, path.size(), path) == 0 && path.size() > best_len) {
      best = &cfg.locations[i];
      best_len = path.size();
    }
  }
  return best;
}

// =============================
//      Debug printing
// =============================

void debugPrintServers(const std::vector<ServerConfig> &servers)
{
    std::cout << "=== Parsed servers: " << servers.size() << " ===" << std::endl;

    for (std::size_t i = 0; i < servers.size(); ++i)
    {
        const ServerConfig &s = servers[i];
        std::cout << "Server #" << i << ":\n";
        std::cout << "  host: " << s.host << "\n";
        std::cout << "  port: " << s.port << "\n";
        std::cout << "  root: " << s.root << "\n";
        std::cout << "  server_name: " << s.server_name << "\n";

        std::cout << "  index (default): "
                  << (s.index.empty() ? "<none>" : s.index) << "\n";

        std::cout << "  autoindex (default): ";
        if (s.autoindex == -1)
            std::cout << "<none>\n";
        else
            std::cout << (s.autoindex ? "on" : "off") << "\n";

        if (!s.allow_methods.empty())
        {
            std::cout << "  allow_methods (default):";
            for (std::size_t k = 0; k < s.allow_methods.size(); ++k)
                std::cout << " " << s.allow_methods[k];
            std::cout << "\n";
        }
        else
            std::cout << "  allow_methods (default): <none>\n";

        std::cout << "  client_max_body_size: ";
        if (s.client_max_body_size < 0)
            std::cout << "<none>\n";
        else
            std::cout << s.client_max_body_size << "\n";

        if (!s.error_pages.empty())
        {
            std::cout << "  error_pages (server):\n";
            for (std::map<int, std::string>::const_iterator it = s.error_pages.begin();
                 it != s.error_pages.end(); ++it)
            {
                std::cout << "    " << it->first << " -> " << it->second << "\n";
            }
        }

        std::cout << "  locations: " << s.locations.size() << "\n";
        for (std::size_t j = 0; j < s.locations.size(); ++j)
        {
            const LocationConfig &loc = s.locations[j];
            std::cout << "    Location #" << j << ":\n";
            std::cout << "      path: " << loc.path << "\n";
            std::cout << "      root: "
                      << (loc.root.empty() ? "<inherit>" : loc.root) << "\n";
            std::cout << "      index: "
                      << (loc.index.empty() ? "<inherit>" : loc.index) << "\n";

            std::cout << "      autoindex: ";
            if (loc.autoindex == -1)
                std::cout << "<inherit>\n";
            else
                std::cout << (loc.autoindex ? "on" : "off") << "\n";

            if (loc.client_max_body_size < 0)
                std::cout << "      client_max_body_size: <inherit>\n";
            else
                std::cout << "      client_max_body_size: " << loc.client_max_body_size << "\n";

            if (!loc.allow_methods.empty())
            {
                std::cout << "      allow_methods:";
                for (std::size_t k = 0; k < loc.allow_methods.size(); ++k)
                    std::cout << " " << loc.allow_methods[k];
                std::cout << "\n";
            }
            else
                std::cout << "      allow_methods: <inherit>\n";

            if (!loc.redirect.empty())
                std::cout << "      redirect: " << loc.redirect << "\n";

            if (!loc.upload_to.empty())
                std::cout << "      upload_to: " << loc.upload_to << "\n";

            if (!loc.cgi_path.empty())
            {
                std::cout << "      cgi_path:";
                for (std::size_t k = 0; k < loc.cgi_path.size(); ++k)
                    std::cout << " " << loc.cgi_path[k];
                std::cout << "\n";
            }

            if (!loc.cgi_ext.empty())
            {
                std::cout << "      cgi_ext:";
                for (std::size_t k = 0; k < loc.cgi_ext.size(); ++k)
                    std::cout << " " << loc.cgi_ext[k];
                std::cout << "\n";
            }
        }

        std::cout << "----------------------------------------" << std::endl;
    }
}
