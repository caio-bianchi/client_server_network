#include <unistd.h>     // read, write, close

/* Este é o código do servidor */
#include <sys/types.h>
#include <sys/fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <sys/stat.h>

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAX_CLIENTS   100
#define SERVER_PORT 12345       /* arbitrário, mas cliente e servidor devem combinar. eh a porta de escuta do servidor. */
#define BUF_SIZE     4096           /* tamanho do bloco de transferência */
#define QUEUE_SIZE     10
#define MYGET           1
#define MYLASTACCESS    2
#define ERROR          -1

#define TRUE            1
#define FALSE           0
#define boolean       int


void fatal(char *string)
{
    printf("%s\n", string);
    exit(1);
}

boolean getMessageType(char *token) {
    if (strcmp("MYGET",token) == 0) {
        return MYGET;
    } else if (strcmp("MYLASTACCESS", token) == 0) {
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
    } 
    return type;
}

void writeErrorMsg (char *string, int sa) {
    write(sa, string, strlen(string));
}

int findId (char *id, char **id_vector, int num_clients) {
    boolean found = FALSE;
    int i = 0;
    while (i < num_clients && !found) {
        if (strcmp(id_vector[i], id) == 0) {
            found = TRUE;
            return i;
        }
        i++;
    }
    return -1;
}

int getContentLength (int fd) {
    struct stat st;
    fstat(fd, &st);
    return st.st_size;
}

int main(int argc, char *argv[])
{
    int s, b, l, fd, sa, bytes, on = 1;
    char buf[BUF_SIZE];         /* buffer para arquivo de saída */
    struct sockaddr_in channel; /* mantém endereço IP */
    const char *delim = " ";    // delimitador de token
    char *token,
         *id_client,
         *file_name,
         msg[128];      
    boolean msg_type;
    int client_index;

    char *v_ids [MAX_CLIENTS];
    time_t v_lastacc [MAX_CLIENTS];
    time_t now;
    int num_clients = 0;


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

        if (sa < 0) {
            writeErrorMsg("CZP ERROR\nConnection Failed\n", sa);
            continue;
        }

        read(sa, buf, BUF_SIZE); // leio o que recebo do cliente e coloco no buffer
        
        // Acessa o buffer e separa as informacoes
        msg_type = decodeMessage(buf, &id_client, &file_name);
        
        if (msg_type == ERROR) {
            writeErrorMsg("CZP ERROR\nInvalid Command\n", sa);
        } else if (msg_type == MYGET) {
            // Verificar em qual index que o cliente esta
            client_index = findId(id_client, v_ids, num_clients);
            time(&now);
            // Se ele nao estiver na lista, adiciona e atualiza o numero de clientes
            if (client_index == -1) {
                v_ids[num_clients] = strdup(id_client);
                v_lastacc[num_clients] = now;
                num_clients++;
            } else {
                // caso ele esteja, atualiza seu ultimo acesso
                v_lastacc[client_index] = now;
            }
            // Abre o arquivo
            fd = open(file_name, O_RDONLY);
            if (fd < 0) {
                writeErrorMsg("CZP ERROR\nFile Not Found\n", sa);
                close(sa);
                continue;
            }
            
            int content_len = getContentLength(fd);
            snprintf(msg, sizeof(msg), "CZP OK\nContent-Length: %d\n", content_len);
            write(sa, msg, strlen(msg));
            // Imprime o arquivo no socket, bloco a bloco
            while(1) {
                bytes = read(fd, buf, BUF_SIZE);
                if (bytes <= 0) break;
                write(sa, buf, bytes);
            }
            // Fecha a conexão
            close(fd);
        } else if (msg_type == MYLASTACCESS) {
            char body[128];
            client_index = findId(id_client, v_ids, num_clients);
            if (client_index == -1) {
                strcpy(body, "null\n");
            } else {
                char *time_str = ctime(&v_lastacc[client_index]);
                strncpy(body, time_str, sizeof(body) - 1);
                body[sizeof(body) - 1] = '\0'; 
            }
            int content_len = strlen(body);
            snprintf(msg, sizeof(msg), "CZP OK\nContent-Length: %d\n", content_len);

            write(sa, msg, strlen(msg));  
            write(sa, body, content_len); 
        }
        close(sa);  /* fecha conexão */
    }
    free(v_ids);
}