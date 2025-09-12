#include <unistd.h>     // para read, write, close
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

// Constantes
#define BUF_SIZE 4096
#define DEFAULT_SERVER_PORT 12345 // Server port to be used when both server and client are in localhost or when they are in local network
#define CMD_GET "MyGet"
#define CMD_LAST "MyLastAccess"

// Configura e conecta o socket ao servidor
int setup_connection(char *server_ip_string, int server_port);

// Função utilitária para falha
void fatal(char *string);

// Geração de request Get
char *generateGetMessage(char *client_id, char *file_name);

// Geração de request MyLastAccess
char *generateLastAccessMessage(char *client_id);

// Processamento de respostas de requests MyGet bem-sucedidos
void process_myget_message(char *filename,
                           char *content_start,
                           size_t content_length,
                           int numBytes,
                           char *buffer,
                           int socket_desc);

// Processamento de respostas de requests MyLastAccess bem-sucedidos
void process_mylastaccess_message(char *content_start, size_t content_length, int numBytes, char *buffer, int socket_desc);

// Processamento de respostas do tipo OK
void process_OK_message(char *buffer,
                        char *command,
                        char *filename,
                        int numBytes,
                        int socket_desc);

// Processamento de respostas do tipo ERROR
void process_ERROR_message(char *buffer);

// Processamento de respostas do servidor
void process_server_response(int socket_desc,
                            char *command,
                            char *filename,
                        char *buffer);


// Gera a mensagem de request com base no comando e argumentos
char *generate_message(int argc, char **argv, char **file_name);

void check_user_params(int argc, char **argv);