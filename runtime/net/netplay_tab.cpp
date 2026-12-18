// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The settings window's "Online co-op" tab (bozo/net/netplay_tab.h).
#include "bozo/net/netplay_tab.h"

#include "bozo/app/settings_tabs.h"

#include "imgui.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace bozo::net
{
    namespace
    {
        struct Form
        {
            char address[128] = "";
            int port = 7777;
            int delay = 3;
            int slot = 0;
            int joinSlot = 1;
            int mode = 0; // 0 host, 1 join
            int reach = -1; // the host: 0 an invite code, 1 an address and a forwarded port (-1: not chosen yet)
            char name[kNameBytes + 1] = "";
            bool nameRead = false;
            std::string error;
        };

        const char *stateName(SessionState s)
        {
            switch (s)
            {
            case SessionState::Idle: return "Not connected";
            case SessionState::Listening: return "Waiting for the other player";
            case SessionState::Connecting: return "Connecting";
            case SessionState::Accepted: return "Connected";
            case SessionState::Transferring: return "Sending the game state";
            case SessionState::Running: return "Playing online";
            case SessionState::Ended: return "Session over";
            }
            return "";
        }

        void draw(Lockstep &net, Form &f)
        {
            namespace ui = bozo::app::ui;
            const LockstepStatus st = net.status();
            const bool active = (st.hasSession && !st.session.ended) || st.inviting;
            std::string noInvite;
            const bool invites = Invite::available(noInvite);
            if (f.reach < 0)
                f.reach = invites ? 0 : 1;

            // Online play is new: said first, in the invite code's gold, before anyone starts a session.
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f),
                               "Experimental: online play is new and has had little testing between homes. A session may "
                               "stall, drop a player or fall out of sync.");
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            ImGui::TextWrapped("Each player on their own PC, with the same build of the game. Only the controllers cross the "
                               "network: every game runs the same frames. Online is off until you start a session below.");
            ImGui::TextDisabled("Start it before the game's player selection: the other players' pads are opened by the session.");
            ImGui::Spacing();

            if (!f.nameRead)
            {
                const std::string kept = net.name();
                std::snprintf(f.name, sizeof f.name, "%s", kept.c_str());
                f.nameRead = true;
            }
            ui::beginRow("Your name", "Shown to the other players over your characters, from the next session.");
            ImGui::SetNextItemWidth(ui::rowWidth());
            ImGui::InputTextWithHint("##name", "Player", f.name, sizeof f.name);
            if (ImGui::IsItemDeactivatedAfterEdit())
            {
                net.setName(f.name);
                const std::string kept = net.name();
                std::snprintf(f.name, sizeof f.name, "%s", kept.c_str());
            }
            ui::reportFocus("text", f.name);
            ui::endRow(ImGui::IsItemFocused());
            ImGui::Spacing();

            if (!active)
            {
                ui::heading("Start a session");
                const char *modes[] = {"Host", "Join"};
                ui::choiceRow("Mode", "Host waits for the other player; Join connects to a host.", &f.mode, modes, 2);
                if (f.mode == 0)
                {
                    const char *reaches[] = {"Invite code", "Address and port"};
                    ui::choiceRow("Others join with", "An invite code works through most routers with nothing to set up. "
                                  "Address and port needs a UDP port forwarded on your router.", &f.reach, reaches, 2);
                    if (f.reach == 0 && !invites)
                        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", noInvite.c_str());
                    if (f.reach == 1)
                        ui::sliderRow("UDP port", "The port the others connect to (forward it on your router).", &f.port, 1024, 65535, "%d");
                    const char *slots[] = {"Player 1", "Player 2", "Player 3", "Player 4"};
                    ui::choiceRow("Your player", "The controller slot you play; the other player gets the next one.", &f.slot, slots, 4);
                    ui::sliderRow("Input delay", "Frames the controllers are held back so the network can keep up (3 is 50 ms).", &f.delay, 1, 15, "%d frames");
                }
                else
                {
                    ui::beginRow("Invite code", "The code the host gives you, like 4817263-guitarist-revenge "
                                 "(or the host's address and port, like 203.0.113.5:7777).");
                    ImGui::SetNextItemWidth(ui::rowWidth());
                    ImGui::InputText("##address", f.address, sizeof f.address);
                    ui::reportFocus("text", f.address);
                    ui::endRow(ImGui::IsItemFocused());
                    const char *slots[] = {"Player 1", "Player 2", "Player 3", "Player 4"};
                    ui::choiceRow("Your player", "The controller slot you ask for.", &f.joinSlot, slots, 4);
                }
                if (ui::button(f.mode == 0 ? "Host a session" : "Join the session"))
                {
                    f.error.clear();
                    net.setName(f.name);
                    if (f.mode == 0)
                    {
                        HostSettings h;
                        h.port = static_cast<uint16_t>(f.port);
                        h.delay = static_cast<uint8_t>(f.delay);
                        h.slot = static_cast<uint8_t>(f.slot);
                        h.invite = f.reach == 0;
                        net.startHost(h, f.error);
                    }
                    else
                    {
                        JoinSettings j;
                        j.address = f.address;
                        // A pasted code may carry spaces or a line end.
                        j.address.erase(0, j.address.find_first_not_of(" \t\r\n"));
                        j.address.erase(j.address.find_last_not_of(" \t\r\n") + 1);
                        j.slot = static_cast<uint8_t>(f.joinSlot);
                        net.startJoin(j, f.error);
                    }
                }
                if (!f.error.empty())
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", f.error.c_str());
            }
            else
            {
                ui::heading("Session");
                if (st.inviting && !st.hasSession)
                {
                    ImGui::Text("Connecting to the host");
                    ImGui::TextDisabled("%s", st.invite.text.c_str());
                    if (ui::button("Cancel"))
                        net.leave();
                    return;
                }
                const SessionStatus &s = st.session;
                if (s.host && st.hasInvite)
                {
                    ImGui::Text("Invite code");
                    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.6f);
                    ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", st.inviteCode.c_str());
                    ImGui::PopFont();
                    if (ui::button("Copy the code"))
                        ImGui::SetClipboardText(st.inviteCode.c_str());
                    ImGui::TextDisabled("Give it to the other players (a message, a chat): they type it in Join. "
                                        "Nothing to set up on your router.");
                    ImGui::Spacing();
                }
                ImGui::Text("%s", stateName(s.state));
                if (!s.text.empty() && !(st.hasInvite && s.state == SessionState::Listening)) // (its loopback port)
                    ImGui::TextDisabled("%s", s.text.c_str());
                if (s.state == SessionState::Transferring)
                    ImGui::ProgressBar(s.transfer, ImVec2(-1.0f, 0.0f));
                if (st.hasInvite)
                {
                    if (st.invite.linked > 0)
                        ImGui::Text("%s%s", s.host ? "Linked to the other players" : "Linked to the host",
                                    st.invite.relayed ? ", through a relay (a little more delay)" : ", directly");
                }
                else if (s.host)
                    ImGui::Text("Hosting on UDP port %u", static_cast<unsigned>(s.port));
                else
                    ImGui::Text("Joined %s", s.peer.text().c_str());
                if (st.live)
                {
                    if (s.peers.size() <= 1)
                        ImGui::Text("You are player %d, the other player is player %d", s.localSlot + 1, s.remoteSlot + 1);
                    else
                    {
                        ImGui::Text("You are player %d", s.localSlot + 1);
                        for (const PeerStatus &p : s.peers)
                            ImGui::Text("Player %d: %s%s, ping %.0f ms", p.slot + 1,
                                        st.hasInvite ? "invited" : p.address.text().c_str(),
                                        p.name.empty() ? "" : (" (" + p.name + ")").c_str(), p.rttMs);
                    }
                    std::string names;
                    for (int slot = 0; slot < 4; ++slot)
                        if (playerMask() & (1u << slot))
                        {
                            const std::string n = playerName(slot);
                            names += (names.empty() ? "" : ", ") + std::string("player ") + std::to_string(slot + 1) + " " +
                                     (n.empty() ? "(no name)" : n);
                        }
                    if (!names.empty())
                        ImGui::TextDisabled("Names: %s", names.c_str());
                    ImGui::Text("Ping %.0f ms, input delay %d frames", s.rttMs, static_cast<int>(s.delay));
                    ImGui::Text("Waited for the other player on %llu frames (%.0f ms)",
                                static_cast<unsigned long long>(s.stalls), s.stalledMs);
                    ImGui::Text("Packets: %llu sent, %llu received",
                                static_cast<unsigned long long>(s.sent), static_cast<unsigned long long>(s.received));
                    if (s.desynced)
                        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "Out of sync at frame %u: %s",
                                           s.lastDesync.frame, s.host ? "sending the game state again" : "waiting for the host's state");
                    else
                        ImGui::TextColored(ImVec4(0.45f, 0.9f, 0.5f, 1.0f), "In sync (checked up to frame %u)", s.lastMatchedFrame);
                    if (s.desyncs)
                        ImGui::TextDisabled("%u out of sync, %u repaired", s.desyncs, s.repairs);
                    ImGui::TextDisabled("Pause, fast forward, cheats and loading states are off while you play online.");
                }
                bool repair = st.autoRepair;
                if (s.host && ui::toggleRow("Repair automatically", "Resend the game state when the two games drift apart.", &repair))
                    net.setAutoRepair(repair);
                if (s.host && st.live && ui::button("Resync now"))
                    net.resync();
                if (s.host && st.live)
                    ImGui::SameLine();
                if (ui::button("Leave the session"))
                    net.leave();
            }
            if (!st.message.empty() && !active)
                ImGui::TextWrapped("%s", st.message.c_str());
            if (!st.exportedCards.empty())
                ImGui::TextWrapped("Last session's memory cards: %s", st.exportedCards.c_str());
            if (st.hasSession && st.live)
            {
                ImGui::Spacing();
                ImGui::TextDisabled("The game plays on a copy of the host's memory cards; your own cards are not touched. "
                                    "The copy is written to a folder when the session ends.");
            }
        }
    }

    void registerNetplayTab(Lockstep &lockstep)
    {
        auto form = std::make_shared<Form>();
        bozo::app::ui::registerTab("Online co-op", [&lockstep, form] { draw(lockstep, *form); });
    }
}
