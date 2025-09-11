#include <unistd.h>     // read, write, close

/* Este é o código do servidor */
#include <sys/types.h>
#include <sys/fcntl.h>
// #include <sys/socket.h>
// #include <netinet/in.h>
// #include <netdb.h>

// Para windows
#include <winsock2.h>
#include <ws2tcpip.h>

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define SERVER_PORT 12345       /* arbitrário, mas cliente e servidor devem combinar. eh a porta de escuta do servidor. */
#define BUF_SIZE 4096           /* tamanho do bloco de transferência */
#define QUEUE_SIZE 10
#define MYGET 1
#define MYLASTACCESS 2
#define ERROR -1

#define TRUE        1
#define FALSE       0
#define boolean   int

void fatal(char *string)
{
    printf("%s\n", string);
    exit(1);
}

boolean getTypeMessage(char *token) {
    if (strcmp("MYGET",token) == 0) {
        return MYGET;
    } else if (strcmp("MYSLASTACCESS", token) == 0) {
        return MYLASTACCESS;
    } else {
        return ERROR;
    }
}

boolean decodeMessage(char *buf, char **id_client, char **file_name) {
    char *token = NULL;
    const char *delim = " ";
    boolean type;

    token = strtok(buf, delim);
    *id_client = token;
    token = strtok(NULL, delim);
    type = getMessageType(token);
    if (type == MYGET) {
        token = strtok(NULL, delim);
        *file_name = token;
        token = strtok(NULL, delim);
        if (strcmp("CZP", token) == 0) {
            printf("Mensagem recebida com sucesso!\n");
        }
    } else if (type == MYLASTACCESS) {
        token = strtok(NULL, delim);
        *file_name = NULL;
        if (strcmp("CZP", token) == 0) {
            printf("Mensagem recebida com sucesso!\n");
        }
    } else if (type == ERROR) {
        fatal("Comando invalido\n");
    }

    return type;
}

int main(int argc, char *argv[])
{
    int s, b, l, fd, sa, bytes, on = 1;
    time_t last_access = NULL;
    char buf[BUF_SIZE];         /* buffer para arquivo de saída */
    struct sockaddr_in channel; /* mantém endereço IP */
    const char *delim = " ";    // delimitador de token
    char *token,
         *id_client,
         *file_name,
         *msg;      
    boolean msg_type;          
    

    /* Monta estrutura de endereços para vincular ao soquete. */
    memset(&channel, 0, sizeof(channel));
    channel.sin_family = AF_INET;
    channel.sin_addr.s_addr = htonl(INADDR_ANY);
    channel.sin_port = htons(SERVER_PORT);

    /* Abertura passiva. Espera a conexão. */
    s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); /* cria soquete */
    if (s < 0) fatal("socket failed");
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (char *) &on, sizeof(on));

    b = bind(s, (struct sockaddr *) &channel, sizeof(channel));
    if (b < 0) fatal("bind failed");

    l = listen(s, QUEUE_SIZE); /* especifica tamanho da fila */
    if (l < 0) fatal("listen failed");
    
    /* O soquete agora está preparado e vinculado. Espera conexão e a processa. */
    while (1) {
        sa = accept(s, 0, 0); /* bloqueia solicitação de conexão. 
        sa eh o socket da conexão com o cliente em específico. 
        The accept() function shall extract the first connection on the queue of pending connections, create a new socket
         with the same socket type protocol and address family as the specified socket, and allocate
          a new file descriptor for that socket.*/
        if (sa < 0) fatal("accept failed");
        read(sa, buf, BUF_SIZE); /* lê nome do arquivo do soquete e coloca no buffer */
        
        // Acessa o buffer e separa as informacoes
        msg_type = decodeMessage(buf, &id_client, &file_name);

        if (msg_type == MYGET) {
            // abre o arquivo em file_name
            fd = open(file_name, O_RDONLY);
            // caso nao consiga
            if (fd < 0) 
                fatal("open failed");
            while (1) {
                // lê o arquivo e grava um bloco de 4096 bytes no buffer
                bytes = read(fd, buf, BUF_SIZE);
                // verifica se é final do arquivo
                if (bytes <= 0) break;
                // imprime o bloco em SA
                write(sa, buf, bytes);
            }
        }

        
        close(fd);  /* fecha arquivo */
        close(sa);  /* fecha conexão */
    }
}