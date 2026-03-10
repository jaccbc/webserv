/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vamachad <vamachad@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2025/11/10 19:28:48 by tgrunho-          #+#    #+#             */
/*   Updated: 2026/01/21 21:17:16 by joandre-         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Webserv.hpp"
#include <iostream>


int main(int argc, char **argv, char** envp)
{
  try {
    std::string configPath = "config/default.conf";

    if (argc > 2) {
      std::cerr << "Uso: " << argv[0] << " [ficheiro_config]" << std::endl;
      throw std::runtime_error("Invalid number of arguments");
    }

    if (argc == 2)
      configPath = argv[1];

    WebServ ws(configPath, envp);
    ws.run();
  }
  catch (const std::exception &e) {
    std::cerr << e.what() << std::endl;
    return 1;
  }
  return 0;
}
