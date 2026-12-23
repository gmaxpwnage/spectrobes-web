#pragma once

#include <array>
#include <cassert>
#include <cstring>
#include <string>
#include <vector>
#include "../game/wifi/web_upload.hpp"

namespace web_upload_test {
using spectrobes::Bytes;
using spectrobes::WebUpload;

inline void testWebUpload() {
    // Bit 7 of byte 0 and bit 2 of byte 1 never show in the code.
    const WebUpload::Address ones{0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const auto all = WebUpload::consoleCode(ones);
    assert(std::string(all.data(), all.size()) == "3ZZFZZZZZZ");
    assert(WebUpload::consoleCode({0x80, 0x04, 0, 0, 0, 0}) == WebUpload::consoleCode({}));
    const auto web = WebUpload::webCode({0x10, 0, 0, 0, 0, 1});
    assert(std::string(web.data(), web.size()) == "D74TR0G00000001");
    assert(WebUpload::shift('I') == 'I' && WebUpload::shift('Z') == 'C');

    assert(WebUpload::partNumber(101, 0) == 1 && WebUpload::partNumber(201, 2) == 6);
    assert(WebUpload::partNumber(102, 1) == 8 && WebUpload::partNumber(223, 0) == 133);
    assert(WebUpload::rank(0) == 1 && WebUpload::rank(1500) == 2 && WebUpload::rank(65534) == 6);
    assert(WebUpload::rank(65535) == 0);
    assert(WebUpload::reply(0, "200 OK").kind == WebUpload::Reply::success);
    assert(WebUpload::reply(0, nullptr).code == 400 && WebUpload::reply(0, "3").code == 400);
    assert(WebUpload::reply(0, "503").code == 500 && WebUpload::reply(-5, "200").error == -5);

    std::vector<uint8_t> save(0x1C00);
    save[0x12E4] = 0x40, save[0x12E5] = 0x42, save[0x12E6] = 0x0F; // 1,000,000
    save[0x1554] = 3;  // item 47
    save[0x1555] = 1;  // item 48, but it is worn
    save[0x1579] = 48;
    save[0x154C] = 0x05; // equipment 1 and 3
    save[0x1574] = 3;    // and 3 is worn
    save[0x1B7D + 2] = 40;
    save[0x1B84 + 8] = 0x34, save[0x1B84 + 9] = 0x12;
    // Place 1: species 102 in colour 2 with part 1.
    uint8_t* record = save.data() + 0x1124 + 64;
    record[0] = 102, record[4] = 90, record[8] = 30, record[12] = 20;
    record[16] = 2, record[17] = 12, record[18] = 1 << 1;
    const char name[] = "Komainu";
    for (unsigned i = 0; i < 8; ++i) record[32 + 2 * i] = uint8_t(name[i] ? name[i] : '!');

    const Bytes bytes{save.data(), save.size()};
    const auto items = WebUpload::items(bytes);
    assert(items.size() == 4);
    assert(items[0].code == 47 && !items[0].equipped && items[1].code == 1 && !items[1].equipped);
    assert(items[2].code == 3 && items[2].equipped && items[3].code == 48 && items[3].equipped);

    const auto body = WebUpload::body(bytes);
    assert(body.size() == 66 + 4 * 4 + 7 * 30);
    assert(body[0] == 0x40 && body[2] == 0x0F && body[4] == 1 && body[6] == 4 && body[8] == 7);
    assert(body[10 + 2 * 8] == 40 && body[14 + 2 * 8] == 0x34 && body[15 + 2 * 8] == 0x12);
    const uint8_t* first = body.data() + 66 + 16 + 30;
    assert(first[0] == 102 && first[2] == 'K' && first[14] == 'u' && first[16] == 2);
    assert(first[18] == 8 && first[20] == 12 && first[22] == 30 && first[24] == 20 && first[26] == 90 && first[28] == 1);
    // An empty place still sends a part number, 8 below zero.
    const uint8_t* empty = first + 30;
    assert(empty[0] == 0 && empty[18] == 0xF8 && empty[28] == 2);
}

} // namespace web_upload_test

#ifdef REFERENCE_TEST
using spectrobes::WebUpload;
// Ten letters of the console code, then fifteen of the web code.
extern "C" void webUploadCodes(const uint8_t* address, char* out) {
    WebUpload::Address bytes{};
    std::memcpy(bytes.data(), address, bytes.size());
    const auto console = WebUpload::consoleCode(bytes);
    const auto web = WebUpload::webCode(bytes);
    std::memcpy(out, console.data(), console.size());
    std::memcpy(out + console.size(), web.data(), web.size());
}
extern "C" int webUploadShift(int c) { return uint8_t(WebUpload::shift(char(c))); }
extern "C" int webUploadPart(int species, int part) { return WebUpload::partNumber(uint16_t(species), unsigned(part)); }
extern "C" int webUploadRank(int experience) { return WebUpload::rank(uint16_t(experience)); }
// Kind, then the library's error or the status code.
extern "C" void webUploadReply(int error, const char* status, int* out) {
    const auto reply = WebUpload::reply(error, status);
    out[0] = reply.kind, out[1] = reply.error, out[2] = reply.code;
}
extern "C" int webUploadBody(const uint8_t* save, int size, uint8_t* out, int capacity) {
    const auto body = WebUpload::body({save, size_t(size)});
    if (int(body.size()) > capacity) return -1;
    std::memcpy(out, body.data(), body.size());
    return int(body.size());
}
struct OfflineForm {
    std::vector<uint8_t> data;
    void append(const std::string& s) {
        data.insert(data.end(), s.begin(), s.end());
        data.push_back(0);
    }
    void text(const char* name, const std::string& value) { append(name); append(value); }
    void binary(const char* name, const std::vector<uint8_t>& value) {
        append(name);
        data.insert(data.end(), value.begin(), value.end());
    }
};
extern "C" int webUploadForm(const uint8_t* save, const uint8_t* address, uint8_t* out, int capacity) {
    WebUpload::Address bytes{};
    std::memcpy(bytes.data(), address, bytes.size());
    OfflineForm form;
    WebUpload::fields({save, 0x1C00}, bytes, form);
    if (int(form.data.size()) > capacity) return -1;
    std::memcpy(out, form.data.data(), form.data.size());
    return int(form.data.size());
}
#endif
