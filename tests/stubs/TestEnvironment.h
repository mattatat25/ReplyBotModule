#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>

// These mocks exercise the real module's packet handling, not radio encryption.
constexpr uint32_t NODENUM_BROADCAST = 0xffffffff;
constexpr int meshtastic_MeshPacket_decoded_tag = 4;
constexpr int meshtastic_PortNum_TEXT_MESSAGE_APP = 1;

struct meshtastic_NodeInfoLite_public_key_t {
    size_t size;
    uint8_t bytes[32];
};

struct meshtastic_NodeInfoLite {
    char long_name[25] = {};
    char short_name[5] = {};
    bool hasUser = false;
};

inline bool nodeInfoLiteHasUser(const meshtastic_NodeInfoLite *node)
{
    return node && node->hasUser;
}

struct meshtastic_MeshPacket {
    uint32_t from = 0;
    uint32_t to = 0;
    uint32_t channel = 0;
    int which_payload_variant = meshtastic_MeshPacket_decoded_tag;
    bool want_ack = true;
    int rx_rssi = -91;
    float rx_snr = 7.5f;
    int hop_start = 3;
    int hop_limit = 1;
    struct {
        int portnum = meshtastic_PortNum_TEXT_MESSAGE_APP;
        bool want_response = true;
        struct {
            size_t size = 0;
            uint8_t bytes[233] = {};
        } payload;
    } decoded;
};

enum class ProcessMessage { CONTINUE };

extern uint32_t testMillis;
extern bool failAllocation;
inline uint32_t millis() { return testMillis; }
inline bool isBroadcast(uint32_t to) { return to == NODENUM_BROADCAST; }
inline int getHopsAway(const meshtastic_MeshPacket &packet) { return packet.hop_start - packet.hop_limit; }

class SinglePortModule
{
  public:
    SinglePortModule(const char *, int port) : ourPortNum(port) {}
    virtual ~SinglePortModule() = default;
    virtual void setup() {}
    virtual bool wantPacket(const meshtastic_MeshPacket *) = 0;
    virtual ProcessMessage handleReceived(const meshtastic_MeshPacket &) = 0;

  protected:
    int ourPortNum;
    bool isPromiscuous = false;
    meshtastic_MeshPacket *allocDataPacket()
    {
        return failAllocation ? nullptr : new meshtastic_MeshPacket();
    }
};

class NodeDB
{
  public:
    uint32_t ourNode = 0x12345678;
    std::map<uint32_t, meshtastic_NodeInfoLite> nodes;
    std::map<uint32_t, size_t> keySizes;
    uint32_t getNodeNum() const { return ourNode; }
    meshtastic_NodeInfoLite *getMeshNode(uint32_t sender)
    {
        const auto it = nodes.find(sender);
        return it == nodes.end() ? nullptr : &it->second;
    }
    bool copyPublicKey(uint32_t sender, meshtastic_NodeInfoLite_public_key_t &key)
    {
        key.size = keySizes[sender];
        return key.size != 0;
    }
};

class Channels
{
  public:
    uint32_t primary = 0;
    uint32_t getPrimaryIndex() const { return primary; }
};

class MeshService
{
  public:
    std::vector<meshtastic_MeshPacket> sent;
    void sendToMesh(meshtastic_MeshPacket *packet)
    {
        sent.push_back(*packet);
        delete packet;
    }
};

struct TestOwner {
    bool is_licensed = false;
};

extern NodeDB *nodeDB;
extern Channels channels;
extern MeshService *service;
extern TestOwner owner;

#define LOG_DEBUG(...) ((void)0)
#define LOG_WARN(...) ((void)0)
