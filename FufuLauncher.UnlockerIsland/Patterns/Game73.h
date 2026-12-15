/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include "../Core/Compatibility.h"
#include "Patterns.h"

namespace Game73
{
    struct Image
    {
        uint32_t size;
        uint32_t timestamp;

        bool Matches() const
        {
            if (Compatibility::GetImageSize() != size) return false;
            const auto base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
            const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
            return nt->FileHeader.TimeDateStamp == timestamp;
        }
    };

    // YuanShen.exe SHA-256 b77b586ddc5d69ec7f1f70db3c44dcf18fe2a59842f7277427215a4c99f7645e
    inline constexpr Image CN{0x164BE000, 0x6B0FE040};
    // GenshinImpact.exe SHA-256 c4710d789c15879e99c9239d96ed2b8f78fe4d500bfac5e626e50dc63de8b7dc
    inline constexpr Image OS{0x164CB000, 0x6B0FEFC5};

    inline const Image& SelectedImage()
    {
        return Offsets::IsOS ? OS : CN;
    }

    struct Location
    {
        uint32_t rva;
        uint32_t length;
        const char* bytes;

        template<size_t N>
        constexpr Location(uint32_t address, const char (&pattern)[N]) :
            rva(address), length(N / 3), bytes(pattern)
        {
            static_assert(N % 3 == 0, "Use space-separated two-digit bytes");
        }
    };

    // Each pair is ordered CN, OS. Never scan for a substitute on mismatch.
    struct Site
    {
        Location cn;
        Location os;

        constexpr Site(Location cn, Location os) : cn(cn), os(os) {}

        const Location& Selected() const { return Offsets::IsOS ? os : cn; }

        uint8_t* Resolve() const
        {
            const auto& image = SelectedImage();
            const auto& loc = Selected();
            if (!image.Matches() || loc.rva >= image.size || loc.length > image.size - loc.rva) return nullptr;
            auto address = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)) + loc.rva;
            return Scanner::ScanUniqueMainMod(loc.bytes, address, loc.length) == address ? address : nullptr;
        }
    };

    // Non-leaf entries must also start at an x64 unwind boundary.
    // Leaf thunks and instruction sites inside a function use Site.
    struct Entry : Site
    {
        using Site::Site;

        uint8_t* Resolve() const
        {
            if (!SelectedImage().Matches()) return nullptr;
            const auto& loc = Selected();
            return static_cast<uint8_t*>(Compatibility::ResolveFunctionEntry(loc.rva, loc.bytes, loc.length));
        }
    };

    // Unity and UI
    inline constexpr Site GetFrameCount{
        {0x004D24D0, "E9 6B 8F D4 00 CC CC CC"},
        {0x004CEF30, "E9 4B 43 D4 00 CC CC CC"}};
    inline constexpr Site SetFrameCount{
        {0x004EBD70, "E9 DB F6 D2 00 CC CC CC"},
        {0x004E6E20, "E9 6B C4 D2 00 CC CC CC"}};
    inline constexpr Entry SetSyncCount{
        {0x004E46C0, "40 53 48 83 EC 20 8B D9 E8 A3 78 E3 00 8B D3 48 8B C8 48 83 C4 20 5B E9"},
        {0x004DB930, "40 53 48 83 EC 20 8B D9 E8 73 84 E3 00 8B D3 48 8B C8 48 83 C4 20 5B E9"}};
    inline constexpr Entry ChangeFOV{
        {0x01514310, "40 53 48 83 EC 60 0F 29 74 24 50 48 8B D9 0F 28 F1 E8 2A C9 D4 FF 48 85"},
        {0x0150C150, "40 53 48 83 EC 60 0F 29 74 24 50 48 8B D9 0F 28 F1 E8 2A C9 D4 FF 48 85"}};
    inline constexpr Site DisplayFog{
        {0x0152A070, "0F B6 02 88 01 8B 42 04 89 41 04 F3 0F 10 52 14 F3 0F 10 4A 10 F3 0F 10"},
        {0x01521EB0, "0F B6 02 88 01 8B 42 04 89 41 04 F3 0F 10 52 14 F3 0F 10 4A 10 F3 0F 10"}};
    inline constexpr Entry FindGameObject{
        {0x004CA590, "40 53 48 83 EC 50 48 89 4C 24 60 48 8D 54 24 20 48 8D 4C 24 60 E8 76 E5"},
        {0x004C2260, "40 53 48 83 EC 50 48 89 4C 24 60 48 8D 54 24 20 48 8D 4C 24 60 E8 E6 E6"}};
    inline constexpr Entry SetActive{
        {0x004C95C0, "48 89 5C 24 08 57 48 83 EC 20 0F B6 FA 48 8B D9 48 85 C9 74 22 E8 36 36"},
        {0x004C12D0, "48 89 5C 24 08 57 48 83 EC 20 0F B6 FA 48 8B D9 48 85 C9 74 22 E8 26 36"}};
    inline constexpr Entry GetActive{
        {0x004D5A60, "40 53 48 83 EC 20 48 8B D9 48 85 C9 74 17 E8 9D 71 FF FF 48 85 C0 74 0D"},
        {0x004D1480, "40 53 48 83 EC 20 48 8B D9 48 85 C9 74 17 E8 7D 34 FF FF 48 85 C0 74 0D"}};
    inline constexpr Entry GetName{
        {0x004CEF20, "40 53 48 81 EC 80 00 00 00 48 8B D9 48 85 C9 0F 84 DC 00 00 00 E8 D6 DC"},
        {0x004C6C20, "40 53 48 81 EC 80 00 00 00 48 8B D9 48 85 C9 0F 84 DC 00 00 00 E8 D6 DC"}};
    inline constexpr Site StringNew{
        {0x14C13930, "48 85 C9 0F 85 D7 FC 87 EB 31 C0 C3"},
        {0x14C230A0, "48 85 C9 0F 85 A7 85 86 EB 31 C0 C3"}};
    inline constexpr Entry ShowDialog{
        {0x149F03B0, "41 57 41 56 41 54 56 57 53 48 83 EC 28 4C 89 CB 4D 89 C6 49 89 D7 49 89"},
        {0x149FFFA0, "41 57 41 56 41 54 56 57 53 48 83 EC 28 4C 89 CB 4D 89 C6 49 89 D7 49 89"}};
    inline constexpr Entry QuestBanner{
        {0x0F2E11B0, "41 57 41 56 41 54 56 57 55 53 48 81 EC A0 00 00 00 0F 29 B4 24 90 00 00"},
        {0x0F30B5A0, "41 57 41 56 41 54 56 57 55 53 48 81 EC A0 00 00 00 0F 29 B4 24 90 00 00"}};
    inline constexpr Entry SetupPlayerProfilePage{
        {0x080D1F70, "41 57 41 56 41 54 56 57 55 53 48 83 EC 30 48 89 CE 80 3D 0F 85 94 FD 00"},
        {0x080C6860, "41 57 41 56 41 54 56 57 55 53 48 83 EC 30 48 89 CE 80 3D 14 D0 94 FD 00"}};
    inline constexpr Entry UpdateInnerTarget{
        {0x06F193A0, "41 57 41 56 56 57 55 53 48 81 EC C8 00 00 00 44 0F 29 84 24 B0 00 00 00"},
        {0x06F17430, "41 57 41 56 56 57 55 53 48 81 EC C8 00 00 00 44 0F 29 84 24 B0 00 00 00"}};
    inline constexpr Entry PlayerPerspective{
        {0x09BC2BF0, "56 57 55 48 83 EC 20 80 3D 1F 5D B0 FB 01 74 6C F3 0F 11 89 84 01 00 00"},
        {0x09BBB720, "56 57 55 48 83 EC 20 80 3D DA A3 B1 FB 01 74 6C F3 0F 11 89 74 01 00 00"}};
    inline constexpr Entry EventCamera{
        {0x0CD8EA80, "41 57 41 56 56 57 55 53 48 83 EC 38 48 89 D7 48 89 CE 80 3D AD F5 90 F8"},
        {0x0CD78BC0, "41 57 41 56 56 57 55 53 48 83 EC 38 48 89 D7 48 89 CE 80 3D 33 C2 95 F8"}};
    inline constexpr Entry AvatarPaimonAppear{
        {0x0FD532E0, "41 56 56 57 53 48 83 EC 28 44 89 C3 48 89 D6 48 89 CF 80 3D 7D D1 CD F5"},
        {0x0FD40520, "41 56 56 57 53 48 83 EC 28 44 89 C3 48 89 D6 48 89 CF 80 3D 06 97 CE F5"}};
    inline constexpr Entry HideOtherPaimon{
        {0x0FD53410, "48 83 EC 28 49 89 D0 80 3D F1 CC 91 F5 01 74 0C 4C"},
        {0x0FD40650, "48 83 EC 28 49 89 D0 80 3D 0B FA 91 F5 01 74 0C 4C"}};

    // Input manager and camera access
    inline constexpr Site InputRoot{
        {0x09613113, "48 8B 15 76 A7 0D FC 48 8B 92 70 71 00 00"},
        {0x096214F3, "48 8B 15 56 53 0C FC 48 8B 92 B0 5F 00 00"}};
    inline constexpr Entry SwitchInput{
        {0x0B3B2390, "55 41 57 41 56 41 54 56 57 53 48 81 EC B0 00 00 00 48 8D AC 24 80 00 00"},
        {0x0B39E410, "55 41 57 41 56 41 54 56 57 53 48 81 EC B0 00 00 00 48 8D AC 24 80 00 00"}};
    inline constexpr Site CameraCurrent{
        {0x150DF9F0, "E9 BB B8 3E EB"},
        {0x150ECF40, "E9 6B 60 3D EB"}};
    inline constexpr Site AllCameras{
        {0x150DFA00, "E9 8B 1F EF EB"},
        {0x150ECF50, "E9 7B C8 ED EB"}};
    inline constexpr Site ComponentTransform{
        {0x150ED6D0, "E9 8B 8F 3D EB"},
        {0x150FABB0, "E9 EB 39 3C EB"}};
    inline constexpr Entry GetPosition{
        {0x150E8130, "56 48 83 EC 20 48 89 CE C7 41 08 00 00 00 00 48 C7 01 00 00 00 00 48 89"},
        {0x150F5650, "56 48 83 EC 20 48 89 CE C7 41 08 00 00 00 00 48 C7 01 00 00 00 00 48 89"}};
    inline constexpr Site SetPosition{
        {0x150E8170, "E9 6B E8 3D EB"},
        {0x150F5690, "E9 8B 92 3C EB"}};
    inline constexpr Entry GetRotation{
        {0x150E8560, "56 48 83 EC 20 48 89 CE 0F 57 C0 0F 11 01 48 89 D1 48 89 F2 E8 27 5F 3E"},
        {0x150F5A80, "56 48 83 EC 20 48 89 CE 0F 57 C0 0F 11 01 48 89 D1 48 89 F2 E8 07 07 3D"}};
    inline constexpr Site SetRotation{
        {0x150E85F0, "E9 9B 5F 3E EB"},
        {0x150F5B10, "E9 7B 07 3D EB"}};

    // Team, synthesis and clock pages
    inline constexpr Entry CheckCanEnter{
        {0x100B16D0, "48 83 EC 38 80 3D D4 7A 96 F5 00 0F 84 74 02 00 00 48 8B 05 A8 C1 63 F5"},
        {0x100FECD0, "48 83 EC 38 80 3D 5B 4C 91 F5 00 0F 84 77 02 00 00 48 8B 05 68 7B 5E F5"}};
    inline constexpr Entry OpenTeamPage{
        {0x0F7CA5B0, "56 57 53 48 83 EC 20 89 CB 80 3D 63 D9 24 F6 00 0F 84 92 00 00 00 48 8B"},
        {0x0F7C47E0, "56 57 53 48 83 EC 20 89 CB 80 3D BF CC 24 F6 00 0F 84 92 00 00 00 48 8B"}};
    inline constexpr Entry OpenTeam{
        {0x1010CD10, "56 57 53 48 83 EC 40 0F 29 74 24 30 48 89 CE 80 3D 32 D7 90 F5 00 0F 84 F2 01 00 00 8B 46 20 48"
                     " 8B 7E 10 83 F8 01"},
        {0x10100540, "56 57 53 48 83 EC 40 0F 29 74 24 30 48 89 CE 80 3D 49 34 91 F5 00 0F 84 F2 01 00 00 8B 46 20 48"
                     " 8B 7E 10 83 F8 01"}};
    inline constexpr Site TeamTimers{
        {0x1010CE15, "F3 0F 10 87 70 06 00 00 F3 0F 10 B7 68 07 00 00 0F 2E C6 76 5F E8 91 C3 3B F0 F3 0F 58 F0 F3 0F"
                     " 11 B7 68 07 00 00"},
        {0x10100645, "F3 0F 10 87 B8 06 00 00 F3 0F 10 B7 D8 06 00 00 0F 2E C6 76 5F E8 71 08 3C F0 F3 0F 58 F0 F3 0F"
                     " 11 B7 D8 06 00 00"}};
    inline constexpr Site TeamReady{
        {0x0A270E90, "83 BA D0 01 00 00 00 75 0F 83 BA B8 01 00 00 03 0F 94 C0"},
        {0x0A267890, "83 BA 00 02 00 00 00 75 0F 83 BA E0 01 00 00 03 0F 94 C0"}};
    inline constexpr Entry CraftPartner{
        {0x09570D00, "55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC E8 01 00 00 48 8D AC 24 80 00 00 00 48 C7 85 58 01"},
        {0x0957D210, "55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC E8 01 00 00 48 8D AC 24 80 00 00 00 48 C7 85 58 01"}};
    inline constexpr Entry CraftEntry{
        {0x08F9EFD0, "41 56 56 57 53 48 83 EC 48 48 89 CE 80 3D 76 49 A9 FC 00 0F 84 35 02 00"},
        {0x08F9AE30, "41 56 56 57 53 48 83 EC 48 48 89 CE 80 3D 5C 1A A9 FC 00 0F 84 35 02 00"}};
    inline constexpr Site CheckCanOpenMap{
        {0x08F9E6D3, "E8 08 E7 FF FF 84 C0 0F 85 4F 08 00 00 48 8B 46 58"},
        {0x08F9A533, "E8 88 EC FF FF 84 C0 0F 85 49 08 00 00 48 8B 46 68"}};
    inline constexpr Entry ClockPageOk{
        {0x0D072BD0, "56 57 55 53 48 83 EC 28 80 3D 54 44 65 F8 01 0F 84 D9 01 00 00 80 B9 55 02 00 00 00 74 09"},
        {0x0D065C20, "56 57 55 53 48 83 EC 28 80 3D 74 42 60 F8 01 0F 84 D9 01 00 00 80 B9 46 02 00 00 00 74 09"}};
    inline constexpr Entry ClockPageClose{
        {0x07848D90, "56 57 53 48 83 EC 20 48 89 CE 80 3D E5 69 E8 FD 01 74 6A 48 8B 8E 00 02"},
        {0x07846190, "56 57 53 48 83 EC 20 48 89 CE 80 3D 2D A2 E0 FD 01 74 6A 48 8B 8E 18 02"}};
    inline constexpr Entry ClockPageFinish{
        {0x0D071660, "56 48 83 EC 30 48 89 CE 31 D2 E8 71 01 00 00 48 8B 05 1A C2 67 F8 48 8B"},
        {0x0D064880, "56 48 83 EC 30 48 89 CE 31 D2 E8 01 F4 FF FF 48 8B 05 BA 1F 68 F8 48 8B"}};
    inline constexpr Entry ClockPageBack{
        {0x0D0723F0, "56 57 48 83 EC 38 0F 29 74 24 20 48 89 CE 80 3D AD 23 9C F8 00 0F 84 0F"},
        {0x0D063990, "56 57 48 83 EC 38 0F 29 74 24 20 48 89 CE 80 3D A1 A1 9C F8 00 0F 84 08"}};

    // Damage text and color overloads
    inline constexpr Entry DamageText{
        {0x0FDD2F40, "41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 48 02 00 00 44 0F 29 BC 24 30 02 00 00 44 0F 29 B4"},
        {0x0FDC8280, "41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 48 02 00 00 44 0F 29 BC 24 30 02 00 00 44 0F 29 B4"}};
    inline constexpr Entry DamageColorA{
        {0x0FDD24B0, "56 57 53 48 83 EC 30 80 3D 58 51 8A F5 01 0F 84 24 01 00 00 48 8B 05 E5"},
        {0x0FDC9350, "56 57 53 48 83 EC 30 80 3D CA 85 8C F5 01 0F 84 24 01 00 00 48 8B 05 3D"}};
    inline constexpr Entry DamageColorB{
        {0x0FDD2A70, "56 57 53 48 83 EC 30 80 3D 8B 4B 8A F5 01 0F 84 0E 01 00 00 48 8B 05 25"},
        {0x0FDC7DB0, "56 57 53 48 83 EC 30 80 3D 68 9B 8C F5 01 0F 84 0E 01 00 00 48 8B 05 DD"}};
    inline constexpr Entry DamageColor1{
        {0x0FDD4220, "56 48 83 EC 20 45 89 C1 48 89 CE 80 3D DD 33 8A F5 01 74 15 4C 8B 42 60"},
        {0x0FDC6E80, "56 48 83 EC 20 45 89 C1 48 89 CE 80 3D 91 AA 8C F5 01 74 15 4C 8B 42 60"}};
    inline constexpr Entry DamageColor2{
        {0x0FDD26B0, "56 48 83 EC 20 45 89 C1 48 89 CE 80 3D 45 4F 8A F5 01 74 15 4C 8B 42 48"},
        {0x0FDC7D50, "56 48 83 EC 20 45 89 C1 48 89 CE 80 3D C8 9B 8C F5 01 74 15 4C 8B 42 48"}};
    inline constexpr Entry DamageColor3{
        {0x0FDD4280, "56 48 83 EC 20 45 89 C1 48 89 CE 80 3D 7E 33 8A F5 01 74 15 4C 8B 42 58"},
        {0x0FDC6E20, "56 48 83 EC 20 45 89 C1 48 89 CE 80 3D F7 AA 8C F5 01 74 15 4C 8B 42 58"}};
    inline constexpr Entry DamageColor4{
        {0x0FDD2450, "56 48 83 EC 20 45 89 C1 48 89 CE 80 3D A4 51 8A F5 01 74 15 4C 8B 42 40"},
        {0x0FDC7CF0, "56 48 83 EC 20 45 89 C1 48 89 CE 80 3D 2E 9C 8C F5 01 74 15 4C 8B 42 40"}};

    // Reward dialog and BagSlotUpdate
    inline constexpr Entry SetupResinList{
        {0x0D5C7510, "56 57 48 83 EC 38 48 89 CE 80 3D 67 99 44 F8 00 0F 84 D6 01 00 00 80 3D"},
        {0x0D5BDF30, "56 57 48 83 EC 38 48 89 CE 80 3D 75 B9 44 F8 00 0F 84 D6 01 00 00 80 3D"}};
    inline constexpr Site ResinListRead{
        {0x0D5C7533, "48 8B 8E 38 02 00 00 48 85 C9 0F 84"},
        {0x0D5BDF53, "48 8B 8E 30 02 00 00 48 85 C9 0F 84"}};
    inline constexpr Entry RefreshResinList{
        {0x0D5C5A60, "41 57 41 56 56 57 53 48 83 EC 20 48 89 CE 80 3D 3A B4 44 F8 00 0F 84 7A"},
        {0x0D5BBC70, "41 57 41 56 56 57 53 48 83 EC 20 48 89 CE 80 3D 48 DC 44 F8 00 0F 84 7A"}};
    inline constexpr Site RefreshView{
        {0x0D5C5A88, "48 8B 86 20 02 00 00 48 85 C0 74 07 48 83 78 10 00"},
        {0x0D5BBC98, "48 8B 86 38 02 00 00 48 85 C0 74 07 48 83 78 10 00"}};
    inline constexpr Site SetupCall{
        {0x0D5C5AAC, "E8 5F 1A 00 00 48 89 F1 84 DB"},
        {0x0D5BBCBC, "E8 6F 22 00 00 48 89 F1 84 DB"}};
    inline constexpr Entry ResinSetupView{
        {0x0D5C8170, "56 48 83 EC 20 48 89 CE 80 3D 32 8D 44 F8 00 74 4E 80 3D E7 44 10 F8 01"},
        {0x0D5BBBC0, "56 48 83 EC 20 48 89 CE 80 3D 71 DC 44 F8 00 74 51 80 3D EA 32 0C F8 01"}};
    inline constexpr Site ViewObject{
        {0x0D5C8192, "48 8B 4E 28 48 85 C9 74 6E"},
        {0x0D5BBBE2, "48 8B 8E C8 00 00 00 48 85 C9 74 6E"}};
    inline constexpr Site ViewStore{
        {0x0D5C81A7, "48 89 86 20 02 00 00 48 85"},
        {0x0D5BBBFA, "48 89 86 38 02 00 00 48 85"}};
    inline constexpr Site RefreshJump{
        {0x0D5C81CA, "E9 91 D8 FF FF"},
        {0x0D5BBC1D, "E9 4E 00 00 00"}};
    inline constexpr Entry ResinContextShow{
        {0x0D5C8220, "56 53 48 83 EC 28 89 D3 48 89 CE 80 3D 3F 44 10 F8 01 74 23 48 89 F1 84"},
        {0x0D5BC400, "56 53 48 83 EC 28 89 D3 48 89 CE 80 3D B3 2A 0C F8 01 74 23 48 89 F1 84"}};
    inline constexpr Entry ResinContextDisable{
        {0x0D5C5DF0, "48 83 EC 28 48 89 CA 80 3D 60 68 10 F8 01 74 0C 48 89 D1 48 83 C4 28 E9"},
        {0x0D5BBFA0, "48 83 EC 28 48 89 CA 80 3D 15 2F 0C F8 01 74 0C 48 89 D1 48 83 C4 28 E9"}};
    inline constexpr Entry InventoryChanged{
        {0x0D448490, "56 57 48 81 EC 88 00 00 00 41 89 D0 48 89 CA 48 8B 05 EA 53 2A F8 80 3D"},
        {0x0D439360, "56 57 48 81 EC 88 00 00 00 41 89 D0 48 89 CA 48 8B 05 DA D4 2A F8 80 3D"}};
    inline constexpr Site BagSlotUpdate{
        {0x0D44850E, "C7 07 1E 01 00 00"},
        {0x0D4393DE, "C7 07 1E 01 00 00"}};
    inline constexpr Site InventoryRead{
        {0x0D5C75E3, "48 8B 05 A6 62 12 F8 48 8B B8 C0 62 00 00 48 8B 88 D0 73 00 00 48 85 C9 74 0A BA C9 00 00 00 E8"
                     " F9 72 E5 FF"},
        {0x0D5BE003, "48 8B 05 46 88 12 F8 48 8B B8 20 5F 00 00 48 8B 88 50 61 00 00 48 85 C9 74 0A BA C9 00 00 00 E8"
                     " 89 58 E5 FF"}};
    inline constexpr Entry ItemCount{
        {0x0D41E900, "56 57 48 83 EC 28 89 D6 80 3D 58 D1 24 F8 01 0F 84 DE 00 00 00 48 8B 05"},
        {0x0D4138B0, "56 57 48 83 EC 28 89 D6 80 3D 05 A9 27 F8 01 0F 84 DE 00 00 00 48 8B 05"}};

    // Item-source navigation
    inline constexpr Entry SourceEntry{
        {0x08FA00E0, "41 57 41 56 41 54 56 57 55 53 48 83 EC 20 89 D6 48 89 CF 80 3D 80 38 A9"},
        {0x08F9E620, "41 57 41 56 41 54 56 57 55 53 48 83 EC 20 89 D6 48 89 CF 80 3D 18 E2 A8"}};
    inline constexpr Site GuardCall{
        {0x08FA0110, "E8 CB CC FF FF 84 C0 74 0F"},
        {0x08F9E650, "E8 6B AB FF FF 84 C0 74 0F"}};
    inline constexpr Entry SourceGuard{
        {0x08F9CDE0, "56 48 83 EC 20 80 3D A4 6A A9 FC 00 0F 84 84 01 00 00 48 8B 05 97 0A 75 FC 80 3D EB FB 70 FC 01"
                     " 0F 84 8C 01 00 00 48 8B 88 C0 62 00 00"},
        {0x08F991C0, "56 48 83 EC 20 80 3D 29 37 A9 FC 00 0F 84 84 01 00 00 48 8B 05 77 D6 74 FC 80 3D 85 5F 6B FC 01"
                     " 0F 84 8C 01 00 00 48 8B 88 20 5F 00 00"}};
    inline constexpr Entry DungeonTypeCheck{
        {0x08BDBF50, "56 57 48 83 EC 28 89 CE 48 8B 05 31 19 B1 FC 80 3D AB BA AF FC 01 74 3A 48 8B 88 C0 62 00 00 48"
                     " 85 C9 74 4E E8 07 A2 A5 02"},
        {0x08BDD860, "56 57 48 83 EC 28 89 CE 48 8B 05 E1 8F B0 FC 80 3D D4 F6 AF FC 01 74 3A 48 8B 88 20 5F 00 00 48"
                     " 85 C9 74 4E E8 B7 27 A2 02"}};
    inline constexpr Site DailyFightCall{
        {0x08F9CE9F, "B9 03 00 00 00 E8 A7 F0 C3 FF 84 C0"},
        {0x08F9927F, "B9 03 00 00 00 E8 D7 45 C4 FF 84 C0"}};

    // Camera input, state blending and third-person pose
    inline constexpr Entry ViewInput{
        {0x096130E0, "56 57 48 83 EC 78 44 0F 29 44 24 60 0F 29 7C 24 50 0F 29 74 24 40 44 89"},
        {0x096214C0, "56 57 48 83 EC 78 44 0F 29 44 24 60 0F 29 7C 24 50 0F 29 74 24 40 44 89"}};
    inline constexpr Site InputFilter{
        {0x09613153, "4C 89 81 A8 01 00 00 84 C0 0F 84 F1 00 00 00 F2 0F 10 B9 F0 01 00 00 49"},
        {0x09621533, "4C 89 81 D4 01 00 00 84 C0 0F 84 F1 00 00 00 F2 0F 10 B9 CC 01 00 00 49"}};
    inline constexpr Entry ViewDispatch{
        {0x0CD95E30, "56 57 53 48 81 EC 80 00 00 00 44 0F 29 5C 24 70 44 0F 29 54 24 60 44 0F 29 4C 24 50 44 0F 29 44"
                     " 24 40 0F 29 7C 24 30 0F 29 74 24 20 80 3D B9 81 90 F8 01 0F 84 9F 01 00 00"},
        {0x0CD85B30, "56 57 53 48 81 EC 80 00 00 00 44 0F 29 5C 24 70 44 0F 29 54 24 60 44 0F 29 4C 24 50 44 0F 29 44"
                     " 24 40 0F 29 7C 24 30 0F 29 74 24 20 80 3D 0A F3 94 F8 01 0F 84 9F 01 00 00"}};
    inline constexpr Site DispatchGate{
        {0x0CD95E9E, "F3 0F 10 0D 7A D9 36 F5 0F 2E C8 0F 96 81 BC 17 00 00 48 8B 81 D8 08 00 00 48 85 C0 74 13 48 83"
                     " 78 10 00 74 0C 48 83 78 30 00 74 05 0F 2E C8 76 2D"},
        {0x0CD85B9E, "F3 0F 10 0D 9A 4C 37 F5 0F 2E C8 0F 96 81 79 14 00 00 48 8B 81 58 07 00 00 48 85 C0 74 13 48 83"
                     " 78 10 00 74 0C 48 83 78 30 00 74 05 0F 2E C8 76 2D"}};
    inline constexpr Site DispatchConvert{
        {0x0CD95F40, "48 8D B1 40 04 00 00 48 89 CF E8 91 D6 FF FF 0F 28 F0 E8 69 32 73 F3 66 44 0F 6F 0D 10 26 30 F5"
                     " 66 45 0F EF C1 F3 44 0F 59 C6 F3 44 0F 10 15 8D 6C 31 F5 F3 45 0F 59 C2 F3 44 0F 10 1D 1B 6F 30"
                     " F5 F3 41 0F 58 C3 F3 44 0F 5E C0 0F 57 C0 F3 41 0F 5A C0 F2 0F 11 87 48 04 00 00 48 89 F9 E8 2D"
                     " BC FE FF 0F 28 F0 E8 15 32 73 F3 66 41 0F EF F9 F3 0F 59 FE F3 41 0F 59 FA F3 41 0F 58 C3 F3 0F"
                     " 5E F8 0F 57 C0 F3 0F 5A C7 F2 0F 11 87 50 04 00 00 48 89 F9 48 89 F2 0F 28 74 24 20 0F 28 7C 24"
                     " 30 44 0F 28 44 24 40 44 0F 28 4C 24 50 44 0F 28 54 24 60 44 0F 28 5C 24 70 48 81 C4 80 00 00 00"
                     " 5B 5F 5E E9 28 B7 FE FF"},
        {0x0CD85C40, "48 8D B1 E8 07 00 00 48 89 CF E8 D1 F8 FF FF 0F 28 F0 E8 79 B2 73 F3 66 44 0F 6F 0D 10 99 30 F5"
                     " 66 45 0F EF C1 F3 44 0F 59 C6 F3 44 0F 10 15 8D DF 31 F5 F3 45 0F 59 C2 F3 44 0F 10 1D 1B E2 30"
                     " F5 F3 41 0F 58 C3 F3 44 0F 5E C0 0F 57 C0 F3 41 0F 5A C0 F2 0F 11 87 F0 07 00 00 48 89 F9 E8 ED"
                     " 00 00 00 0F 28 F0 E8 25 B2 73 F3 66 41 0F EF F9 F3 0F 59 FE F3 41 0F 59 FA F3 41 0F 58 C3 F3 0F"
                     " 5E F8 0F 57 C0 F3 0F 5A C7 F2 0F 11 87 F8 07 00 00 48 89 F9 48 89 F2 0F 28 74 24 20 0F 28 7C 24"
                     " 30 44 0F 28 44 24 40 44 0F 28 4C 24 50 44 0F 28 54 24 60 44 0F 28 5C 24 70 48 81 C4 80 00 00 00"
                     " 5B 5F 5E E9 78 05 FF FF"}};
    inline constexpr Entry HorizontalSensitivity{
        {0x0CD935E0, "56 57 48 83 EC 28 80 3D F6 A9 90 F8 01 0F 84 F7 00 00 00 80 3D E9 AA 90"},
        {0x0CD85520, "56 57 48 83 EC 28 80 3D 3B F9 94 F8 01 0F 84 F7 00 00 00 80 3D 4E FA 94"}};
    inline constexpr Entry VerticalSensitivity{
        {0x0CD81BD0, "56 57 48 83 EC 28 80 3D 92 C3 91 F8 01 0F 84 F7 00 00 00 80 3D F9 C4 91"},
        {0x0CD85D90, "56 57 48 83 EC 28 80 3D 6E F1 94 F8 01 0F 84 F7 00 00 00 80 3D DE F1 94"}};
    inline constexpr Entry DeltaTime{
        {0x004C91C0, "48 83 EC 28 E8 E7 C3 D9 00 F3 0F 10 80 B8 00 00 00 48 83 C4 28 C3"},
        {0x004C0ED0, "48 83 EC 28 E8 17 C5 D9 00 F3 0F 10 80 B8 00 00 00 48 83 C4 28 C3"}};
    inline constexpr Entry SendEvent{
        {0x0CD81730, "56 57 53 48 81 EC 10 01 00 00 48 89 D6 48 89 CA 80 3D CF C8 91 F8 01 0F"},
        {0x0CD76280, "56 57 53 48 81 EC 10 01 00 00 48 89 D6 48 89 CA 80 3D C5 EB 95 F8 01 0F"}};
    inline constexpr Entry BlenderTick{
        {0x06C12230, "41 57 41 56 41 55 41 54 56 57 55 53 B8 E8 19 00 00 E8 7A C2 C0 FA 48 29"},
        {0x06C0C150, "41 57 41 56 41 55 41 54 56 57 55 53 B8 E8 19 00 00 E8 9A A1 C0 FA 48 29"}};
    inline constexpr Site BlendTimers{
        {0x06C1227B, "F3 0F 10 BE DC 01 00 00 F3 44 0F 10 8E E0 01 00 00 0F 28 C7 F3 0F 58 C1 F3 0F 11 86 DC 01 00 00"},
        {0x06C0C19B, "F3 44 0F 10 4E 74 F3 0F 10 7E 7C 0F 28 C7 F3 0F 58 C1 F3 0F 11 46 7C F3 41 0F 5E C1"}};
    inline constexpr Entry CollisionTick{
        {0x0E75D520, "41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 28 04 00 00 44 0F 29 84 24"},
        {0x0E754380, "41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 28 04 00 00 44 0F 29 84 24"}};
    inline constexpr Site CollisionGuard{
        {0x0E75D585, "80 BE 91 02 00 00 00 0F 85 ED 03 00 00 80 BB A0 02 00 00 00"},
        {0x0E7543E5, "80 BE 91 02 00 00 00 0F 85 ED 03 00 00 80 BB 7A 02 00 00 00"}};
    inline constexpr Site CollisionLookAt{
        {0x0E75D5C6, "0F 10 87 A8 00 00 00 48 8B 87 B8 00 00 00 48 89 83 60 02 00 00 0F 11 83 50 02 00 00"},
        {0x0E754426, "0F 10 87 A8 00 00 00 48 8B 87 B8 00 00 00 48 89 83 E0 01 00 00 0F 11 83 D0 01 00 00"}};
    inline constexpr Entry DistanceCollect{
        {0x0C0A4790, "41 57 41 56 41 55 41 54 56 57 53 48 81 EC C0 00 00 00 0F 29 B4 24 B0 00"},
        {0x0C0A9020, "41 57 41 56 41 55 41 54 56 57 53 48 81 EC C0 00 00 00 0F 29 B4 24 B0 00"}};
    inline constexpr Site DistanceConfig{
        {0x0C0A4BF8, "48 8B 47 18 48 85 C0"},
        {0x0C0A948B, "48 8B 47 20 48 85 C0"}};
    inline constexpr Site DistanceWrite{
        {0x0C0A4C0D, "F2 0F 11 87 40 01 00 00"},
        {0x0C0A94A0, "F2 0F 11 87 C0 02 00 00"}};
    inline constexpr Entry InitializeRadius{
        {0x0C0B1480, "56 57 55 53 48 81 EC B8 00 00 00 66 44 0F 29 8C 24 A0 00 00 00 44 0F 29"},
        {0x0C0A0290, "56 57 55 53 48 81 EC B8 00 00 00 66 44 0F 29 8C 24 A0 00 00 00 44 0F 29"}};
    inline constexpr Site RadiusWrite{
        {0x0C0B1606, "F2 0F 11 86 78 04 00 00"},
        {0x0C0A0792, "F2 0F 11 BE 98 04 00 00"}};
    inline constexpr Entry IsRadiusMode{
        {0x0FBB7220, "56 48 83 EC 30 80 3D 20 A0 AE F5 01 74 46 8B 01 44 8B 41 04 85 C0 74 2C 41 81 C0 92 ED EE 50 44"
                     " 39 C0 75 6A 41 B8 D3 33 26 58 44 33 41 08 41 01 C0 41 81 C0 8C 00 36 CA 41 39 D0 0F 94 C0"},
        {0x0FBAAE50, "56 48 83 EC 30 80 3D 9C FE AD F5 01 74 46 8B 01 44 8B 41 04 85 C0 74 2C 41 81 C0 92 ED EE 50 44"
                     " 39 C0 75 6A 41 B8 D3 33 26 58 44 33 41 08 41 01 C0 41 81 C0 8C 00 36 CA 41 39 D0 0F 94 C0"}};
    inline constexpr Entry UnderwaterPre{
        {0x08F423C0, "41 57 41 56 56 57 53 48 81 EC F0 04 00 00 44 0F 29 8C 24 E0 04 00 00 44"},
        {0x08F3A160, "41 57 41 56 56 57 53 48 81 EC F0 04 00 00 44 0F 29 8C 24 E0 04 00 00 44"}};
    inline constexpr Entry UnderwaterMain{
        {0x08F3E350, "41 57 41 56 56 57 53 48 81 EC D0 04 00 00 48 89 CE 80 3D 7F FA 76 FC 01"},
        {0x08F3BED0, "41 57 41 56 56 57 53 48 81 EC D0 04 00 00 48 89 CE 80 3D 12 8B 76 FC 01"}};
    inline constexpr Entry UnderwaterPost{
        {0x08F435F0, "41 56 56 57 55 53 48 81 EC E0 00 00 00 48 89 CE 80 3D EE A7 76 FC 01 0F"},
        {0x08F3C990, "41 56 56 57 55 53 48 81 EC E0 00 00 00 48 89 CE 80 3D 43 80 76 FC 01 0F"}};
    // Verify all three mask handles used by Pre. A nearby routine clears eight unrelated handles.
    inline constexpr Entry UnderwaterClear{
        {0x08F407A0, "56 57 48 83 EC 28 80 3D 4A D6 76 FC 01 0F 84 E5 00 00 00 48 8D B1 60 01 00 00 80 3D 1D D6 76 FC"
                     " 01 0F 84 FD 00 00 00 8B 16 85 D2 79 3B 48 8D B1 44 01 00 00 80 3D 03 D6 76 FC 01 0F 84 10 01 00"
                     " 00 8B 16 85 D2 79 51 48 8D B1 3C 01 00 00"},
        {0x08F38E70, "56 57 48 83 EC 28 80 3D 81 BB 76 FC 01 0F 84 E5 00 00 00 48 8D B1 58 01 00 00 80 3D 67 BB 76 FC"
                     " 01 0F 84 FD 00 00 00 8B 16 85 D2 79 3B 48 8D B1 10 01 00 00 80 3D 4D BB 76 FC 01 0F 84 10 01 00"
                     " 00 8B 16 85 D2 79 51 48 8D B1 20 01 00 00"}};

    // Cooking and expedition
    inline constexpr Entry CookHandler{
        {0x095863F0, "41 56 56 57 55 53 48 83 EC 20 48 89 D3 48 89 CE 80 3D 1C 3B 4A FC 00 0F"},
        {0x0956E330, "41 56 56 57 55 53 48 83 EC 20 48 89 D3 48 89 CE 80 3D 62 44 4B FC 00 0F"}};
    inline constexpr Site CookEntity{
        {0x09586480, "48 85 DB 0F 84 4E 02 00 00"},
        {0x0956E3C0, "48 85 DB 0F 84 50 02 00 00"}};
    inline constexpr Site CookPage{
        {0x095865B1, "48 8B 0D 08 56 20 FC E8 F3 17 EE F6 48 89 C3 48 89 C1 E8 E8 F8 6F 02 48 8B 0D F9 55 20 FC E8 DC"
                     " 17 EE F6 49 89 C6 48 89 C1 31 D2 E8 1F 3B C3 FD"},
        {0x0956E4F4, "48 8B 0D 95 4F 21 FC E8 B0 98 EF F6 48 89 C3 48 89 C1 E8 25 EF 70 02 48 8B 0D 86 4F 21 FC E8 99"
                     " 98 EF F6 49 89 C6 48 89 C1 31 D2 E8 1C 2E C4 FD"}};
    inline constexpr Site CookFire{
        {0x095865EE, "40 84 ED 74 18 4D 85 F6 0F 84 F9 00 00 00 41 C7 86 80 02 00 00 00 00 00 00 31 C0 EB 1C"},
        {0x0956E531, "40 84 ED 74 18 4D 85 F6 0F 84 F8 00 00 00 41 C7 86 94 02 00 00 00 00 00 00 31 C0 EB 1C"}};
    inline constexpr Site CookFireParam{
        {0x09586634, "89 81 8C 02 00 00 48 8B 43 10"},
        {0x0956E577, "89 81 80 02 00 00 48 8B 43 10"}};
    inline constexpr Site CookSubmit{
        {0x09586684, "48 89 C1 E8 14 C3 25 06 40 B7 01"},
        {0x0956E5C6, "48 89 C1 E8 A2 30 26 06 40 B7 01"}};
    inline constexpr Entry ShowPage{
        {0x0F7E29A0, "48 83 EC 28 48 89 CA 48 8B 05 E2 AE F0 F5 80 3D CE 33 F0 F5 01 74 15 48"},
        {0x0F7D1670, "48 83 EC 28 48 89 CA 48 8B 05 D2 51 F1 F5 80 3D 37 06 EC F5 01 74 15 48"}};
    inline constexpr Entry Expedition{
        {0x0956D810, "56 57 53 48 83 EC 30 48 89 CE 80 3D 04 C0 4B FC 00 0F 84 4F 01 00 00 80"},
        {0x0958B430, "56 57 53 48 83 EC 30 48 89 CE 80 3D FC 78 49 FC 00 0F 84 1D 01 00 00 80"}};
    inline constexpr Site ExpeditionParse{
        {0x0956D834, "48 8D 44 24 2C C7 00 00 00 00 00 48 89 D1 48 89 C2 E8 A6 9D 66 0B 84 C0 0F 84 8F 00 00 00"},
        {0x0958B454, "48 8D 44 24 2C C7 00 00 00 00 00 48 89 D1 48 89 C2 E8 B6 BA 65 0B 84 C0 74 76"}};
    inline constexpr Site ExpeditionSubmit{
        {0x0956D954, "48 89 C1 E8 44 50 27 06"},
        {0x0958B542, "48 89 D9 E8 26 61 24 06"}};

    // Regional asset selection and story costumes
    inline constexpr Entry AssetReader{
        {0x06D164A0, "41 57 41 56 41 55 41 54 56 57 55 53 48 83 EC 78 48 89 4C 24 30 80 3D 37 22 93 FE 01 48 89 54 24"
                     " 28"},
        {0x06D102D0, "41 57 41 56 41 55 41 54 56 57 55 53 48 83 EC 78 48 89 4C 24 30 80 3D C7 13 93 FE 01 48 89 54 24"
                     " 28"}};
    inline constexpr Site HashRead{
        {0x06D16540, "FF 90 60 01 00 00 49 89 C6"},
        {0x06D10370, "FF 90 60 01 00 00 49 89 C6"}};
    inline constexpr Site RegionDecision{
        {0x06D165C6, "FF 90 48 01 00 00 41 89 C5 40 0F B6 CF 85 ED 0F 94 C0 39 0D 9E 98 9D FE 0F 84 E8 01 00 00 84 C0"
                     " 0F 84 C6 02 00 00 FF CE 44 89 ED 83 FE 01 77 88"},
        {0x06D103F6, "FF 90 48 01 00 00 41 89 C5 40 0F B6 CF 85 ED 0F 94 C0 39 0D 46 7B 9D FE 0F 84 E5 01 00 00 84 C0"
                     " 0F 84 C3 02 00 00 FF CE 44 89 ED 83 FE 01 77 88"}};
    inline constexpr Entry ResourceIdentifier{
        {0x06F8E6D0, "41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 88 00 00 00 48 89 D6 48 89 54 24 68 80 3D 99 A4 6B"
                     " FE 01 0F 84 F3 04 00 00 4C 8B 61 48 4D 85 E4 0F 84 22 05 00 00 49 83 7C 24 10 00 0F"},
        {0x06F8C630, "41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 88 00 00 00 48 89 D6 48 89 54 24 68 80 3D F9 54 6B"
                     " FE 01 0F 84 04 05 00 00 4C 8B 61 50 4D 85 E4 0F 84 33 05 00 00 49 83 7C 24 20 00 0F"}};
    inline constexpr Site PackResource{
        {0x06F8E85F, "41 C1 FC 02 44 89 E0 F7 D8 41 0F 48 C4 48 81 E6 00 FF FF FF 48 C1 E6 18 48 09 F0"},
        {0x06F8C7BF, "41 C1 FC 02 44 89 E0 F7 D8 41 0F 48 C4 48 81 E6 00 FF FF FF 48 C1 E6 18 48 09 F0"}};
}
