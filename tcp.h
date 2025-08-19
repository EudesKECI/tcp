// tcp.h
#ifndef TCP_H
#define TCP_H

#include <stdint.h>

#define FLAG_SYN 0x01
#define FLAG_ACK 0x02
#define FLAG_FIN 0x04

/// Structure représentant un segment TCP minimaliste ///
struct tcp_segment
{
    uint32_t seq_num; // Numéro de séquence : identifie l’ordre des paquets envoyés
    uint32_t ack_num; // Numéro d’acquittement : confirme la bonne réception des paquets
    uint8_t flags;    // Champs de contrôle (SYN, ACK, FIN)
    uint16_t length;  // Longueur des données utiles contenues dans "data"
    char data[512];   // Charge utile (payload) : message envoyé par le client/serveur
};

#endif
