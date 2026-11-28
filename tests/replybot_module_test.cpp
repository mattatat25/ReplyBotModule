/*
 * Exercise ReplyBotModule.cpp with mocked firmware services. The assertions pin
 * sender attribution, routing privacy, channel filtering and cooldown behavior.
 * Parser-only tests cannot catch regressions in packet construction or NodeDB
 * name lookup; real-radio/PKI interoperability still needs a hardware test.
 */
#include "TestEnvironment.h"
#include "../ReplyBotModule.h"

#include <cassert>
#include <iostream>
#include <string>

uint32_t testMillis = 100000;
bool failAllocation = false;
NodeDB database;
NodeDB *nodeDB = &database;
Channels channels;
MeshService meshService;
MeshService *service = &meshService;
TestOwner owner;

void resetCase()
{
    testMillis += 100000;
    database.nodes.clear();
    database.keySizes.clear();
    meshService.sent.clear();
    owner.is_licensed = false;
    channels.primary = 0;
    failAllocation = false;
}

meshtastic_MeshPacket command(uint32_t from = 0xabcdef01, const char *text = "/ping")
{
    meshtastic_MeshPacket packet;
    packet.from = from;
    packet.to = NODENUM_BROADCAST;
    packet.decoded.payload.size = std::strlen(text);
    std::memcpy(packet.decoded.payload.bytes, text, packet.decoded.payload.size);
    return packet;
}

std::string replyText()
{
    assert(meshService.sent.size() == 1);
    const auto &packet = meshService.sent.front();
    assert(!packet.want_ack && !packet.decoded.want_response);
    return std::string(reinterpret_cast<const char *>(packet.decoded.payload.bytes), packet.decoded.payload.size);
}

uint32_t unknownKeyDestination(uint32_t sender)
{
#if MESHTASTIC_EXCLUDE_PKI
    return sender;
#else
    (void)sender;
    return NODENUM_BROADCAST;
#endif
}

void test_named_sender_and_known_key_get_identified_dm()
{
    resetCase();
    auto packet = command();
    auto &node = database.nodes[packet.from];
    node.hasUser = true;
    std::strcpy(node.long_name, "KF0WSS");
    database.keySizes[packet.from] = 32;
    ReplyBotModule bot;
    bot.handleReceived(packet);
    assert(replyText() == "🎙️ Mic Check for KF0WSS (!abcdef01): 2 Hops | RSSI -91 | SNR 7.5");
    assert(meshService.sent[0].to == packet.from);
}

void test_unknown_sender_uses_id_and_public_fallback()
{
    resetCase();
    auto packet = command();
    ReplyBotModule bot;
    bot.handleReceived(packet);
    assert(replyText() == "🎙️ Mic Check for !abcdef01: 2 Hops | RSSI -91 | SNR 7.5");
    assert(meshService.sent[0].to == unknownKeyDestination(packet.from));
    assert(meshService.sent[0].channel == packet.channel);
}

void test_short_name_and_control_characters()
{
    resetCase();
    auto packet = command();
    auto &node = database.nodes[packet.from];
    node.hasUser = true;
    std::strcpy(node.long_name, " \t\n");
    std::strcpy(node.short_name, "MATT");
    ReplyBotModule bot;
    bot.handleReceived(packet);
    assert(replyText().find("MATT (!abcdef01)") != std::string::npos);

    resetCase();
    auto &named = database.nodes[packet.from];
    named.hasUser = true;
    std::strcpy(named.long_name, "Matt\nRadio\t");
    bot.handleReceived(packet);
    assert(replyText().find("Matt Radio (!abcdef01)") != std::string::npos);
}

void test_bounded_and_utf8_names()
{
    resetCase();
    auto packet = command();
    auto &node = database.nodes[packet.from];
    node.hasUser = true;
    std::memset(node.long_name, 'x', sizeof(node.long_name));
    ReplyBotModule bot;
    bot.handleReceived(packet);
    assert(replyText().find(std::string(24, 'x') + " (!abcdef01)") != std::string::npos);
    assert(replyText().size() < 160);

    resetCase();
    auto &utf8Node = database.nodes[packet.from];
    utf8Node.hasUser = true;
    std::strcpy(utf8Node.long_name, "Matt 📻");
    bot.handleReceived(packet);
    assert(replyText().find("Matt 📻 (!abcdef01)") != std::string::npos);
}

void test_name_without_user_flag_is_ignored()
{
    resetCase();
    auto packet = command();
    std::strcpy(database.nodes[packet.from].long_name, "stale");
    ReplyBotModule bot;
    bot.handleReceived(packet);
    assert(replyText().find("for !abcdef01:") != std::string::npos);
}

void test_private_command_never_becomes_public()
{
    resetCase();
    auto packet = command();
    packet.to = database.ourNode;
    ReplyBotModule bot;
    bot.handleReceived(packet);
    replyText();
    assert(meshService.sent[0].to == packet.from);
}

void test_channel_and_packet_filters()
{
    resetCase();
    ReplyBotModule bot;
    assert(!bot.wantPacket(nullptr));
    auto packet = command();
    packet.channel = 1;
    bot.handleReceived(packet);
    packet.channel = 0;
    packet.to = 0x99999999;
    bot.handleReceived(packet);
    packet.to = NODENUM_BROADCAST;
    packet.from = database.ourNode;
    bot.handleReceived(packet);
    packet.from = 0;
    bot.handleReceived(packet);
    packet.from = 0xabcdef01;
    packet.which_payload_variant = 5;
    assert(!bot.wantPacket(&packet));
    bot.handleReceived(packet);
    packet.which_payload_variant = meshtastic_MeshPacket_decoded_tag;
    packet.decoded.portnum = 2;
    bot.handleReceived(packet);
    assert(meshService.sent.empty());

    packet = command();
    channels.primary = 2;
    packet.channel = 2;
    bot.handleReceived(packet);
    replyText();
    assert(meshService.sent[0].channel == 2);
}

void test_cooldowns_and_clock_wrap()
{
    resetCase();
    ReplyBotModule bot;
    auto packet = command();
    bot.handleReceived(packet);
    meshService.sent.clear();
    testMillis += 59999;
    bot.handleReceived(packet);
    assert(meshService.sent.empty());
    ++testMillis;
    bot.handleReceived(packet);
    replyText();

    resetCase();
    packet.to = database.ourNode;
    bot.handleReceived(packet);
    meshService.sent.clear();
    testMillis += 14999;
    bot.handleReceived(packet);
    assert(meshService.sent.empty());
    ++testMillis;
    bot.handleReceived(packet);
    replyText();

    resetCase();
    packet.from = 0xfedcba98;
    testMillis = UINT32_MAX - 5000;
    bot.handleReceived(packet);
    meshService.sent.clear();
    testMillis += 14999;
    bot.handleReceived(packet);
    assert(meshService.sent.empty());
    ++testMillis;
    bot.handleReceived(packet);
    replyText();
}

void test_parser_payload_bounds_allocation_and_licensed_mode()
{
    resetCase();
    ReplyBotModule bot;
    bot.handleReceived(command(0xabcdef01, "normal text"));
    bot.handleReceived(command(0xabcdef01, "/pingpong"));
    bot.handleReceived(command(0xabcdef01, ""));
    assert(meshService.sent.empty());
    auto packet = command(0xabcdef01, " \t/PiNg extra text");
    packet.rx_rssi = 125;
    owner.is_licensed = true;
    bot.handleReceived(packet);
    assert(replyText().find("RSSI -75") != std::string::npos);
    assert(meshService.sent[0].to == packet.from);

    resetCase();
    packet = command();
    std::memset(packet.decoded.payload.bytes, ' ', sizeof(packet.decoded.payload.bytes));
    std::memcpy(packet.decoded.payload.bytes, "/ping ", 6);
    packet.decoded.payload.size = 4096;
    database.keySizes[packet.from] = 31;
    bot.handleReceived(packet);
    replyText();
    assert(meshService.sent[0].to == unknownKeyDestination(packet.from));

    resetCase();
    failAllocation = true;
    bot.handleReceived(command());
    assert(meshService.sent.empty());
}

int main()
{
    test_named_sender_and_known_key_get_identified_dm();
    test_unknown_sender_uses_id_and_public_fallback();
    test_short_name_and_control_characters();
    test_bounded_and_utf8_names();
    test_name_without_user_flag_is_ignored();
    test_private_command_never_becomes_public();
    test_channel_and_packet_filters();
    test_cooldowns_and_clock_wrap();
    test_parser_payload_bounds_allocation_and_licensed_mode();
    std::cout << "ReplyBot packet-handler tests passed (PKI excluded=" << MESHTASTIC_EXCLUDE_PKI << ")\n";
}
