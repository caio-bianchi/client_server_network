#include <unistd.h>     // read, write, close

/* Este é o código do servidor */
#include <sys/types.h>
#include <sys/fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define SERVER_PORT 12345       /* arbitrário, mas cliente e servidor devem combinar. eh a porta de escuta do servidor. */
#define BUF_SIZE 4096           /* tamanho do bloco de transferência */
#define QUEUE_SIZE 10

void fatal(char *string)
{
    printf("%s\n", string);
    exit(1);
}

int main(int argc, char *argv[])
{
    int s, b, l, fd, sa, bytes, on = 1;
    time_t last_access = NULL;
    char buf[BUF_SIZE];         /* buffer para arquivo de saída */
    struct sockaddr_in channel; /* mantém endereço IP */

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
        // teste git
        /* Captura e retorna o arquivo. */
        fd = open(buf, O_RDONLY); /* abre arquivo para ser enviado de volta. File descriptor. */
        if (fd < 0) fatal("open failed");

        while (1) { // envio em si do arquivo
            bytes = read(fd, buf, BUF_SIZE); /* lê do arquivo */
            if (bytes <= 0) break;          /* verifica se é final do arquivo */
            write(sa, buf, bytes);          /* grava bytes no soquete */
        }
        close(fd);  /* fecha arquivo */
        close(sa);  /* fecha conexão */
    }
}