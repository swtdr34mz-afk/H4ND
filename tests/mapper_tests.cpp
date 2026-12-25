/* SPDX-License-Identifier: MPL-2.0
 * H4ND's mapper tests, without JUCE: the C++ port (core/Mapper.h) must play test/fixture.txt exactly as the browser's
 * JS did (event by event, the chord's name included), and a few rules checked by hand.
 *   cmake -S tests -B build-tests && cmake --build build-tests && build-tests/mapper_tests test/fixture.txt */
#include "../core/Mapper.h"
#include "../src/LinkProtocol.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace h4nd;
static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            ++fails;                                                                                                   \
            std::printf("FAIL %s:%d  " #c "  ", __FILE__, __LINE__);                                                   \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
        }                                                                                                              \
    } while (0)

static void setParam(Params &p, const std::string &k, int v)
{
#define P(name) if (k == #name) { p.name = v; return; }
    P(hand) P(smooth) P(channel) P(hOn) P(hCC) P(hLo) P(hHi) P(hInv) P(dOn) P(dCC) P(dLo) P(dHi) P(dInv) P(nOn) P(scale)
    P(root) P(octave) P(range) P(velMode) P(vel) P(freeze) P(freezeBtn) P(h2On) P(h2yCC) P(h2xCC)
    P(tOn) P(tCC) P(tLo) P(tHi) P(tInv) P(pOn) P(pCC) P(pLo) P(pHi) P(pInv)
#undef P
    std::printf("unknown parameter %s\n", k.c_str());
    ++fails;
}

static std::string evText(const Event &e)
{
    char b[32];
    std::snprintf(b, sizeof b, "E %c %d %d", e.type == Event::CC ? 'C' : e.type == Event::ON ? 'N' : 'O', e.a, e.b);
    return b;
}

static void fixture(const char *path)
{
    std::ifstream in(path);
    CHECK(in.good(), "no fixture at %s", path);
    std::string line;
    Mapper m;
    Events ev;
    std::vector<std::string> got;
    size_t gi = 0;
    int lineNo = 0, frames = 0, events = 0, mismatches = 0;
    auto flushCheck = [&]() {
        if (gi != got.size() && mismatches < 10) {
            std::printf("FAIL line %d: %d events from C++ not in the fixture (first: %s)\n", lineNo, (int)(got.size() - gi), got[gi].c_str());
            ++fails;
            ++mismatches;
        }
    };
    while (std::getline(in, line)) {
        ++lineNo;
        if (line.empty())
            continue;
        std::istringstream s(line);
        std::string tag;
        s >> tag;
        if (tag == "P") {
            Params p;
            std::string kv;
            while (s >> kv) {
                auto eq = kv.find('=');
                setParam(p, kv.substr(0, eq), std::stoi(kv.substr(eq + 1)));
            }
            m = Mapper();
            m.setParams(p);
        } else if (tag == "F" || tag == "T") {
            flushCheck();
            double t;
            s >> t;
            Frame f;
            if (tag == "F") {
                s >> f.n;
                for (int i = 0; i < f.n; ++i) {
                    std::string side;
                    Hand &h = f.hands[(size_t)i];
                    s >> side >> h.x >> h.y >> h.dist >> h.fist >> h.fingers >> h.turn >> h.pinch;
                    h.side = side[0];
                    h.valid = true;
                }
            }
            m.update(tag == "F" ? &f : nullptr, t, ev);
            got.clear();
            gi = 0;
            for (int i = 0; i < ev.n; ++i)
                got.push_back(evText(ev.e[(size_t)i]));
            ++frames;
        } else if (tag == "E") {
            ++events;
            if (gi >= got.size() || got[gi] != line) {
                if (mismatches < 10)
                    std::printf("FAIL line %d: fixture %s, C++ %s\n", lineNo, line.c_str(), gi < got.size() ? got[gi].c_str() : "(nothing)");
                ++fails;
                ++mismatches;
            }
            ++gi;
        } else if (tag == "S") {
            flushCheck();
            int frozen;
            std::string notes, name;
            s >> frozen >> notes >> name;
            std::string mine;
            for (int i = 0; i < m.notes.count; ++i)
                mine += (i ? "," : "") + std::to_string(m.notes.n[(size_t)i]);
            if (mine.empty())
                mine = "-";
            std::string cn = chordName(m.notes);
            if (cn.empty())
                cn = "-";
            if ((frozen != (m.frozen() ? 1 : 0) || notes != mine || name != cn) && mismatches < 10) {
                std::printf("FAIL line %d: state fixture %d %s %s, C++ %d %s %s\n", lineNo, frozen, notes.c_str(), name.c_str(), m.frozen() ? 1 : 0,
                            mine.c_str(), cn.c_str());
                ++fails;
                ++mismatches;
            }
            gi = got.size();
        }
    }
    std::printf("fixture: %d frames, %d events compared\n", frames, events);
    CHECK(frames > 5000 && events > 5000, "the fixture is too small");
}

static Frame one(double x, double y, double dist, double fist, int fingers, char side = 'R')
{
    Frame f;
    f.n = 1;
    f.hands[0] = {true, side, x, y, dist, fist, fingers};
    return f;
}

static void rules()
{
    Mapper m;
    Params p;
    p.smooth = 0;
    p.freeze = 2;
    m.setParams(p);
    Events ev;
    double t = 0;
    /* three fingers in the middle: A minor pentatonic, the chord at once */
    Frame f = one(0.5, 0.5, 0.5, 0.0, 3);
    m.update(&f, t += 16, ev);
    int ons = 0, ccs = 0;
    for (int i = 0; i < ev.n; ++i) {
        ons += ev.e[(size_t)i].type == Event::ON;
        ccs += ev.e[(size_t)i].type == Event::CC;
    }
    CHECK(ons == 3, "three fingers: three notes (%d)", ons);
    CHECK(ccs == 2, "height and distance: two CCs (%d)", ccs);
    CHECK(m.values.h == 65 && m.values.d == 79, "the CCs' values (%d, %d)", m.values.h, m.values.d);
    /* a fist: after 100 ms frozen (LATCH), the chord stays */
    f = one(0.5, 0.5, 0.5, 1.0, 0);
    for (int i = 0; i < 10; ++i)
        m.update(&f, t += 16, ev);
    CHECK(m.frozen() && m.notes.count == 3, "a fist freezes the chord");
    /* the hand opens: frozen, it keeps sounding */
    f = one(0.5, 0.5, 0.5, 0.0, 5);
    for (int i = 0; i < 40; ++i)
        m.update(&f, t += 16, ev);
    CHECK(m.frozen() && m.notes.count == 3, "frozen: the chord stays when the hand opens");
    /* back, open (moving): nothing changes; a fist again: let go, silence */
    f = one(0.9, 0.9, 0.9, 0.0, 5);
    m.update(&f, t += 16, ev);
    CHECK(ev.n == 0, "frozen: an open hand moving sends nothing (%d)", ev.n);
    f = one(0.9, 0.9, 0.9, 1.0, 0);
    for (int i = 0; i < 10; ++i)
        m.update(&f, t += 16, ev);
    CHECK(!m.frozen() && m.notes.count == 0, "a second fist lets go: silence");
    f = one(0.5, 0.5, 0.5, 1.0, 0);
    for (int i = 0; i < 10; ++i)
        m.update(&f, t += 16, ev);
    for (int i = 0; i < 25; ++i)
        m.update(nullptr, t += 16, ev);
    CHECK(!m.frozen() && m.notes.count == 0, "LATCH: the hand gone lets go");
    /* a hand lost (not frozen): notes off after 300 ms */
    f = one(0.3, 0.5, 0.5, 0.0, 2);
    m.update(&f, t += 16, ev);
    CHECK(m.notes.count == 2, "two fingers: a fifth");
    for (int i = 0; i < 25; ++i)
        m.update(nullptr, t += 16, ev);
    CHECK(m.notes.count == 0, "a lost hand stops its notes");
    /* fewer fingers count at once (the app has settled the count already) */
    f = one(0.5, 0.5, 0.5, 0.0, 4);
    m.update(&f, t += 16, ev);
    f = one(0.5, 0.5, 0.5, 0.0, 1);
    m.update(&f, t += 16, ev);
    CHECK(m.notes.count == 1, "fewer fingers count at once (%d)", m.notes.count);
    /* a fist on its way (the count already 0): the note is not cut before it freezes */
    f = one(0.5, 0.5, 0.5, 0.9, 0);
    m.update(&f, t += 16, ev);
    CHECK(m.notes.count == 1, "a fist on its way cuts nothing (%d)", m.notes.count);
    f = one(0.5, 0.5, 0.5, 0.0, 1);
    m.update(&f, t += 16, ev);
    Events off;
    m.allOff(off);
    CHECK(off.n == 1 && off.e[0].type == Event::OFF && m.notes.count == 0, "all off");
    /* names */
    Notes n;
    n.add(57); n.add(60); n.add(64); n.add(67);
    CHECK(chordName(n) == "Am7", "Am7: %s", chordName(n).c_str());
    Notes c69;
    for (int v : {60, 62, 64, 67, 69}) c69.add(v);
    CHECK(chordName(c69) == "C6/9", "C6/9: %s", chordName(c69).c_str());
}

/* the link's protocol: SHA-1, the WebSocket handshake, frames in and out, the hands' JSON */
static void protocol()
{
    using namespace h4nd::link;
    CHECK(sha1Base64("dGhlIHNhbXBsZSBub25jZQ==258EAFA5-E914-47DA-95CA-C5AB0DC85B11") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", "SHA-1 / base64 of RFC 6455's example");
    CHECK(sha1Base64("abc") == "qZk+NkcGgWq6PiVxeFDCbJzQ2J0=", "SHA-1 of abc");
    std::string req = "GET /h4nd HTTP/1.1\r\nHost: 127.0.0.1:47861\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                      "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nOrigin: https://swtdr34mz-afk.github.io\r\nSec-WebSocket-Version: 13\r\n\r\n";
    Handshake hs = parseHandshake(req);
    CHECK(hs.ok && hs.key == "dGhlIHNhbXBsZSBub25jZQ==" && hs.origin == "https://swtdr34mz-afk.github.io", "handshake parsed");
    CHECK(originAllowed(hs.origin), "the homepage may connect");
    CHECK(originAllowed("http://localhost:8765") && originAllowed("http://127.0.0.1:5500") && originAllowed("null") && originAllowed(""), "local pages may connect");
    CHECK(!originAllowed("https://evil.example") && !originAllowed("https://swtdr34mz-afk.github.io.evil.com") && !originAllowed("http://localhost.evil.com"),
          "other sites may not");
    std::string resp = handshakeResponse(hs.key);
    CHECK(resp.find("Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n") != std::string::npos && resp.find("101") != std::string::npos, "handshake answer");
    /* a masked text frame from a browser */
    const std::string msg = "{\"type\":\"frame\",\"t\":5}";
    std::string fr;
    fr += (char)0x81;
    fr += (char)(0x80 | msg.size());
    const unsigned char mask[4] = {0x37, 0xfa, 0x21, 0x3d};
    fr.append((const char *)mask, 4);
    for (size_t i = 0; i < msg.size(); ++i)
        fr += (char)(msg[i] ^ mask[i % 4]);
    FrameReader rd;
    rd.feed(fr.data(), fr.size() - 3);
    WsMessage out;
    CHECK(!rd.next(out), "half a frame: not yet");
    rd.feed(fr.data() + fr.size() - 3, 3);
    CHECK(rd.next(out) && out.opcode == 1 && out.payload == msg, "a masked text frame read");
    /* long (126) */
    std::string big(300, 'x');
    std::string f2;
    f2 += (char)0x81;
    f2 += (char)(0x80 | 126);
    f2 += (char)(300 >> 8);
    f2 += (char)(300 & 255);
    f2.append((const char *)mask, 4);
    for (size_t i = 0; i < big.size(); ++i)
        f2 += (char)(big[i] ^ mask[i % 4]);
    rd.feed(f2.data(), f2.size());
    CHECK(rd.next(out) && out.payload == big, "a 300-byte frame read");
    std::string sent = encodeText("hello");
    CHECK(sent.size() == 7 && (unsigned char)sent[0] == 0x81 && sent[1] == 5 && sent.substr(2) == "hello", "a text frame written");
    std::string sentBig = encodeText(std::string(70000, 'y'));
    CHECK((unsigned char)sentBig[1] == 127 && sentBig.size() == 70000 + 10, "a 64-bit length written");
    /* the hands' JSON */
    const char *js = "{\"type\":\"frame\",\"t\":123,\"aspect\":1.7778,\"hands\":[{\"side\":\"L\",\"x\":0.25,\"y\":0.5,\"dist\":0.75,\"fist\":0.1,"
                     "\"fingers\":3,\"lm\":[0.1,0.2,0.3,0.4]},{\"side\":\"R\",\"x\":1,\"y\":0,\"dist\":0,\"fist\":0.9,\"fingers\":0,\"lm\":[]}]}";
    Parsed pf;
    CHECK(parseFrame(js, std::strlen(js), pf), "the frame parsed");
    CHECK(pf.frame.n == 2 && pf.frame.hands[0].side == 'L' && pf.frame.hands[0].x == 0.25 && pf.frame.hands[0].fingers == 3 &&
              pf.frame.hands[1].fist == 0.9 && pf.lmCount[0] == 2 && std::fabs(pf.lm[0][3] - 0.4f) < 1e-6 && std::fabs(pf.aspect - 1.7778f) < 1e-4,
          "the frame's values");
    CHECK(!parseFrame("{\"type\":\"hello\"}", 16, pf), "a hello is no frame");
    CHECK(!parseFrame("garbage", 7, pf), "garbage is no frame");
    CHECK(pf.frame.hands[0].turn == 0.5 && pf.frame.hands[0].pinch == 0.0, "an app from before TURN and PINCH: both at rest");
    const char *tp = "{\"type\":\"frame\",\"hands\":[{\"side\":\"R\",\"x\":0.5,\"y\":0.5,\"fingers\":4,\"turn\":0.2,\"pinch\":0.9}]}";
    CHECK(parseFrame(tp, std::strlen(tp), pf) && pf.frame.hands[0].turn == 0.2 && pf.frame.hands[0].pinch == 0.9, "TURN and PINCH through the link");
    const char *bad = "{\"type\":\"frame\",\"hands\":[{\"side\":\"R\",\"x\":1e999,\"y\":-5,\"fingers\":99}]}";
    CHECK(parseFrame(bad, std::strlen(bad), pf) && pf.frame.hands[0].x <= 1.0 && pf.frame.hands[0].y >= 0.0 && pf.frame.hands[0].fingers == 5,
          "nonsense values are clamped");
}

int main(int argc, char **argv)
{
    fixture(argc > 1 ? argv[1] : "test/fixture.txt");
    rules();
    protocol();
    std::printf(fails ? "%d FAILED\n" : "all mapper tests passed\n", fails);
    return fails ? 1 : 0;
}
