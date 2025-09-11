#include <unistd.h>     // read, write, close

/* Esta página contém um programa cliente que pode solicitar um arquivo do*/
/* programa servidor na próxima página. O servidor responde enviando o arquivo inteiro.*/
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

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

    //if (argc != 3) fatal("Usage: client server-name file-name");
    h = gethostbyname(argv[2]); /* pesquisa endereço IP do host */
    if (!h) fatal("gethostbyname failed");

    s = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s < 0) fatal("socket");
    memset(&channel, 0, sizeof(channel));
    channel.sin_family = AF_INET; // usando enderecos IPV4
    memcpy(&channel.sin_addr.s_addr, h->h_addr, h->h_length);
    channel.sin_port = htons(SERVER_PORT);

    c = connect(s, (struct sockaddr *) &channel, sizeof(channel));
    if (c < 0) fatal("connect failed");

    /* Conexão agora estabelecida. */
    char *client_id = argv[1];
    char *server_ip = argv[2];
    char *command = argv[3];
    char *msg;

    if (strcmp("MyLastAccess", command) == 0) {
        msg = generateLastAccessMessage(client_id);
    } else {
        char *file_name = argv[4];
        msg = generateGetMessage(client_id, file_name);
    }

    write(s, msg, strlen(msg));

    /* Captura o arquivo e o escreve na saída padrão. */
    while (1) {
        bytes = read(s, buf, BUF_SIZE); /* lê do soquete */
        if (bytes <= 0) exit(0);        /* verifica final de arquivo */
        write(1, buf, bytes);           /* escreve na saída padrão */
    }
}