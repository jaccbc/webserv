NAME = webserv
CXX = c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++98 -g

SRCS = src/main.cpp src/WebServ.cpp src/Config.cpp src/Parser.cpp src/Server.cpp \
       src/HttpRequest.cpp src/RequestHandler.cpp src/Cgi.cpp

OBJS = $(SRCS:.cpp=.o)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME)

re: fclean all

run: $(NAME)
	valgrind -s --leak-check=full --show-leak-kinds=all --track-origins=yes \
	--track-fds=yes ./$(NAME)

rerun: re run
