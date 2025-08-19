#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "tcp.h"

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 12345

// ====================== SOCKET ======================

// Création du socket UDP (car on simule TCP au-dessus d’UDP)
int create_socket()
{
    int sock = socket(AF_INET, SOCK_DGRAM, 0); // création d'un socket
    if (sock < 0)
    {
        perror("socket");
        exit(1);
    }
    return sock;
}

// Remplissage de la structure d’adresse du serveur
void setup_server_addr(struct sockaddr_in *addr)
{
    addr->sin_family = AF_INET;                     // IPV4
    addr->sin_port = htons(SERVER_PORT);            // port => 12345
    inet_pton(AF_INET, SERVER_IP, &addr->sin_addr); // Conversion IP string -> binaire
}

// ====================== HANDSHAKE (3-way) ======================

// Étape 1 : Envoi du paquet SYN pour demander une connexion
void send_syn(int sockfd,
              struct sockaddr_in *server, socklen_t len,
              struct tcp_segment *syn)
{
    memset(syn, 0, sizeof(*syn));
    syn->seq_num = 0;      // 1er numéro séquence client
    syn->flags = FLAG_SYN; // drapeau SYN

    sendto(sockfd, syn, sizeof(*syn), 0, (struct sockaddr *)server, len); // envoie du SYN
    printf("[Client] Envoyé [SYN] (seq=%u)\n", syn->seq_num);
}

// Étape 2 : Attente du paquet SYN-ACK envoyé par le serveur
void receive_syn_ack(int sockfd,
                     struct sockaddr_in *server, socklen_t *len,
                     struct tcp_segment *syn_ack)
{
    recvfrom(sockfd, syn_ack, sizeof(*syn_ack), 0, (struct sockaddr *)server, len);
    if ((syn_ack->flags & FLAG_SYN) && (syn_ack->flags & FLAG_ACK))
    {
        printf("[Client] Reçu [SYN-ACK] (seq=%u, ack=%u)\n", syn_ack->seq_num, syn_ack->ack_num);
    }
}

// Étape 3 : Réponse ACK finale pour compléter le 3-way handshake
void send_ack(int sockfd,
              struct sockaddr_in *server, socklen_t len,
              struct tcp_segment *syn_ack,
              struct tcp_segment *ack)
{
    memset(ack, 0, sizeof(*ack));
    ack->seq_num = syn_ack->ack_num;    // client met à jour son numérode séquence
    ack->ack_num = syn_ack->length + 1; // accusé de réception pour le SYN du server
    ack->flags = FLAG_ACK;

    sendto(sockfd, ack, sizeof(*ack), 0, (struct sockaddr *)server, len);
    printf("[Client] Envoyé ACK (seq=%u, ack=%u)\n", ack->seq_num, ack->ack_num);
    printf("[+][+] Connexion établie [+][+]\n");
}

// ====================== ENVOI / RÉCEPTION DE DONNÉES ======================

// Envoi de données utilisateur
void send_data(int sockfd,
               struct sockaddr_in *server, socklen_t len,
               struct tcp_segment *seg_server,
               struct tcp_segment *seg_client)
{
    seg_client->flags = 0; //// Aucun drapeau spécial (juste data)
    char data[1024];
    printf("====> Entrez le message : ");
    fgets(data, sizeof(data), stdin);
    data[strcspn(data, "\n")] = '\0'; // Supprime le \n de fgets
    strcpy(seg_client->data, data);
    seg_client->length = strlen(seg_client->data);
    sendto(sockfd, seg_client, sizeof(*seg_client), 0, (struct sockaddr *)server, len);
    printf("[Client] Données envoyées : \"%s\", (seq=%u, ack=%u, len=%u)\n",
           seg_client->data,
           seg_client->seq_num,
           seg_client->ack_num,
           seg_client->length);
}

// Attente d’un ACK de confirmation pour les données envoyées
void wait_data_ack(int sockfd, socklen_t *len,
                   struct sockaddr_in *server,
                   struct tcp_segment *seg_server)
{
    recvfrom(sockfd, seg_server, sizeof(*seg_server), 0, (struct sockaddr *)server, len);
    if (seg_server->flags & FLAG_ACK)
    {
        printf("[Client] [ACK] reçu pour les données (seq=%u, ack=%u)\n", seg_server->seq_num, seg_server->ack_num);
    }
}

// Réception de données envoyées par le serveur
void receive_data(int sockfd,
                  struct sockaddr_in *server,
                  socklen_t *len,
                  struct tcp_segment *seg_server)
{
    recvfrom(sockfd, seg_server, sizeof(*seg_server), 0, (struct sockaddr *)server, len);
    printf("[client] Données reçues : \"%s\" (seq=%u, ack=%u, len=%u)\n",
           seg_server->data, seg_server->seq_num,
           seg_server->ack_num, seg_server->length);
}

// Réponse ACK pour confirmer réception des données du serveur
void send_data_ack(int sockfd,
                   struct sockaddr_in *server,
                   socklen_t len,
                   struct tcp_segment *seg_server,
                   struct tcp_segment *seg_client)
{
    memset(seg_client, 0, sizeof(*seg_client));
    seg_client->seq_num = seg_server->ack_num;                      // c’est le prochain numéro de séquence du client
    seg_client->ack_num = seg_server->seq_num + seg_server->length; // accusé de réception des données reçues
    seg_client->flags = FLAG_ACK;

    sendto(sockfd, seg_client, sizeof(*seg_client), 0, (struct sockaddr *)server, len);
    printf("[Client] [ACK] envoyé (seq=%u, ack=%u)\n", seg_client->seq_num, seg_client->ack_num);
}

// ====================== FERMETURE (4-way handshake) ======================

// Étape 1 : Envoi du FIN pour annoncer fin de communication
void send_fin(int sockfd,
              struct sockaddr_in *server, socklen_t len,
              struct tcp_segment *seg_client)
{
    seg_client->flags = FLAG_FIN; // le drapeau FIN
    seg_client->length = 0;

    sendto(sockfd, seg_client, sizeof(*seg_client), 0, (struct sockaddr *)server, len);
    printf("[Client] [FIN] envoyé  (seq=%u, ack=%u)\n", seg_client->seq_num, seg_client->ack_num);
}

// Étape 2 : Attente de l’ACK du serveur pour ce FIN
void wait_for_fin_ack(int sockfd,
                      struct sockaddr_in *server, socklen_t *len,
                      struct tcp_segment *seg_server)
{
    recvfrom(sockfd, seg_server, sizeof(*seg_server), 0, (struct sockaddr *)server, len);
    if (seg_server->flags & FLAG_ACK)
    {
        printf("[Client] [ACK] reçu (seq=%u, ack=%u) \n", seg_server->seq_num, seg_server->ack_num);
    }
}

// Étape 3 & 4 : Attente du FIN du serveur puis envoi du dernier ACK
void wait_for_server_fin(int sockfd, struct sockaddr_in *server, socklen_t *len,
                         struct tcp_segment *seg_server,
                         struct tcp_segment *seg_client)
{
    recvfrom(sockfd, seg_server, sizeof(*seg_server), 0, (struct sockaddr *)server, len);
    if (seg_server->flags & FLAG_FIN)
    {
        printf("[Client] [FIN] reçu (seq=%u, ack=%u)\n", seg_server->seq_num, seg_server->ack_num);

        // Envoyer ACK final
        memset(seg_client, 0, sizeof(*seg_client));
        seg_client->seq_num = seg_server->ack_num;
        seg_client->ack_num = seg_server->seq_num + 1;
        seg_client->flags = FLAG_ACK;
        sendto(sockfd, seg_client, sizeof(*seg_client), 0, (struct sockaddr *)server, *len);
        printf("[Client] [ACK] final envoyé (seq=%u, ack=%u)\n", seg_client->seq_num, seg_client->ack_num);
    }
}

// ====================== MAIN ======================

int main()
{
    int sockfd = create_socket();
    struct sockaddr_in server_addr;
    socklen_t addr_len = sizeof(server_addr);
    struct tcp_segment seg_server, seg_client;

    // --- Connexion (3-way handshake) ---
    setup_server_addr(&server_addr);
    send_syn(sockfd, &server_addr, addr_len, &seg_client);
    receive_syn_ack(sockfd, &server_addr, &addr_len, &seg_server);
    send_ack(sockfd, &server_addr, addr_len, &seg_server, &seg_client);

    // --- Boucle principale (envoi/réception de données) ---
    int connected = 1;
    while (connected)
    {
        // Envoi de données depuis le client
        send_data(sockfd, &server_addr, addr_len, &seg_server, &seg_client);
        // Si l’utilisateur tape "quit", déclencher le 4-way handshake
        if (strcmp(seg_client.data, "quit") == 0)
        {
            send_fin(sockfd, &server_addr, addr_len, &seg_client);
            wait_for_fin_ack(sockfd, &server_addr, &addr_len, &seg_server);
            wait_for_server_fin(sockfd, &server_addr, &addr_len, &seg_server, &seg_client);
            connected = 0;
            printf("[+][+] Connexion terminée [+][+]\n");
            break;
        }
        // Attente ACK serveur pour mes données
        wait_data_ack(sockfd, &addr_len, &server_addr, &seg_server);

        // Réception des données du serveur
        receive_data(sockfd, &server_addr, &addr_len, &seg_server);

        // Envoi ACK pour confirmer réception
        send_data_ack(sockfd, &server_addr, addr_len, &seg_server, &seg_client);
    }

    // Fermeture du socket local
    close(sockfd);
    return 0;
}
