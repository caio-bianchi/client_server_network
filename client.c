#include <unistd.h>     // read, write, close

/* Esta página contém um programa cliente que pode solicitar um arquivo do*/
/* programa servidor na próxima página. O servidor responde enviando o arquivo inteiro.*/
#include <sys/types.h>
#include <sys/socket.h>
#include <fcntl.h>  
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define SERVER_PORT 12345       /* arbitrário, mas cliente e servidor devem combinar */
#define BUF_SIZE 4096           /* tamanho do bloco de transferência */


void fatal(char *string)
{
    printf("%s\n", string);
    exit(1);
}

char* generateGetMessage(char *client_id, char* file_name)
{
    size_t len = strlen(client_id) + strlen(" MYGET ") + strlen(file_name) + strlen(" CZP") + 1;
    char *message = malloc(len);
    snprintf(message, len, "%s MYGET %s CZP", client_id, file_name);
    return message;
}

char* generateLastAccessMessage(char *client_id)
{
    size_t len = strlen(client_id) + strlen(" MYLASTACCESS ") + strlen(" CZP") + 1;
    char *message = malloc(len);
    snprintf(message, len, "%s MYLASTACCESS CZP", client_id);
    return message;
}

int main(int argc, char **argv)
{
    int c, s, bytes;
    char buf[BUF_SIZE];         /* buffer para arquivo de entrada */
    struct hostent *h;          /* informações sobre servidor */
    struct sockaddr_in channel; /* mantém endereço IP */

    if (!(argc == 4 || argc == 5)) fatal("Usage:\n client client-id server-ip MyGet file-name\n or\n client client-id server-ip MyLastAccess");

    char *client_id = argv[1];
    char *server_ip_string = argv[2]; // IP em formato de string
    char *command = argv[3];
    char *file_name;

    char *msg;

    if (strcmp("MyLastAccess", command) == 0) {
        msg = generateLastAccessMessage(client_id);
    } else if (strcmp("MyGet", command) == 0){
        file_name = argv[4];
        msg = generateGetMessage(client_id, file_name);
    } else{
        fatal("command does not exist");
    }

    s = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s < 0) fatal("socket");
    memset(&channel, 0, sizeof(channel));
    channel.sin_family = AF_INET; // usando enderecos IPV4
    channel.sin_port = htons(SERVER_PORT);

    channel.sin_addr.s_addr = inet_addr(server_ip_string); // a funcao inet_addr converte o ip de string para o formato binario
    if (channel.sin_addr.s_addr < 0) {
        fatal("inet_addr failed: Endereço IP inválido");
    }

    c = connect(s, (struct sockaddr *) &channel, sizeof(channel));
    if (c < 0) fatal("connect failed");

    /* Conexão agora estabelecida. */
    // Envia o Request para o Server
    write(s, msg, strlen(msg));

    // Lê e processa a mensagem recebida
    char *response_buffer = NULL;
    size_t total_bytes_read = 0;
    char temp_buf[BUF_SIZE];
    process_server_response(s, command, file_name);
    close(s);

    // Lê a mensagem do soquete e coloca no buffer

    
    // /* Captura o arquivo e o escreve na saída padrão. */
    // while (1) {
    //     bytes = read(s, buf, BUF_SIZE); /* lê do soquete. Aqui, bytes eh o número de bytes que está recebendo, e recebe no máximo BUF_SIZE bytes por vez. */
    //     if (bytes <= 0) exit(0);        /* verifica final de arquivo */
    //     write(1, buf, bytes);           /* escreve na saída padrão */
    // }
}

void process_server_response(int socket, const char* command, const char* filename) {
    char buffer[BUF_SIZE];
    int numBytes;

    // Lê a primeira parte da resposta do servidor
    numBytes = read(socket, buffer, BUF_SIZE - 1);
    if (numBytes < 0) {
        fatal("erro no read");
    }
    buffer[numBytes] = '\0';
    
    if (strncmp(buffer, "CZP ERROR", 9) == 0) {
        char *error_message = buffer + 10; // Pula "CZP ERROR\n"
        fatal(error_message);
    }
    else if (strncmp(buffer, "CZP OK", 6) == 0){
        // A função strstr() localiza a primeira ocorrência de string2 em string1. 
        // A função ignora o caractere nulo (\0) que termina string2 no processo correspondente.
        char *content_length_start = strstr(buffer, "Content-Length:");
        char *content_length_end = strstr(content_length_start, "\n");

        size_t content_length = 0;
        sscanf(content_length_start, "Content-Length: %zu", &content_length);

        char *content_start = content_length_end + 1;
        // Potencialmente eu já li alguns bytes do conteúdo, então não preciso lê-los novamente.... MEIO BRONCO, CORRIGIR DPS
        // content_start - buffer = header_size
        // numBytes = numero total de bytes lidos
        size_t numBytes_already_read = numBytes - (content_start - buffer);
        if(numBytes_already_read > content_length){
            numBytes_already_read = content_length;
        }

        // Processamento do MyGet
        if (strcmp(command, "MyGet") == 0) {
            int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC); // Se o arquivo nao existir, cria. Se ele ja existir, apaga tudo e escreve de novo.

            if (numBytes_already_read > 0) {
                write(fd, content_start, numBytes_already_read);
            }

            size_t remaining_bytes = content_length - numBytes_already_read;
            while (remaining_bytes > 0) {
                size_t numBytesToRead;
                if (remaining_bytes < BUF_SIZE) numBytesToRead = remaining_bytes;
                else numBytesToRead = BUF_SIZE;
                
                numBytes = read(socket, buffer, numBytesToRead);
                if (numBytes <= 0) break;
                write(fd, buffer, numBytes);
                remaining_bytes -= numBytes;
            }

            close(fd);
            printf("Arquivo salvo com sucesso!\n");
        }
        
        // Processamento do MyLastAccess
        else if (strcmp(command, "MyLastAccess") == 0) {
            printf("Resposta do MyLastAccess: ");
            if(content_start > 0) {
                write(1, content_start, content_length);           /* escreve na saída padrão */
            }
            printf("\n");
        }
    }
    else {
        fatal("Invalid message from server.");
    }
}