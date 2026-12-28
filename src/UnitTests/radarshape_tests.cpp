#include "doctest/doctest.h"
// The rules are in src/Inc/radarshape.h, and src/WinTrek/sectorsight.cpp calls them.
#include "radarshape.h"

#include <random>

namespace {
    typedef std::vector<RadarEye> Eyes;

    RadarEye Ball(float x, float y, float z, float range)
    {
        return { x, y, range, 0.0f, 0.0f, z, 0.0f };
    }

    RadarEye Ship(float x, float y, float z, float range, const RadarSpot& back)
    {
        const float length = std::sqrt(back * back);
        return { x, y, range, back.x / length, back.y / length, z, back.z / length };
    }

    // From the south and above, as F3 shows a whole sector
    RadarCamera Camera()
    {
        RadarCamera camera;
        camera.position = { 0.0f, -16000.0f, 14000.0f };
        camera.back = { 0.0f, -std::sqrt(0.5f), std::sqrt(0.5f) };
        camera.pixels = 2700.0f;
        camera.nearest = 1000.0f;
        camera.farthest = 40000.0f;
        return camera;
    }

    struct Piece
    {
        RadarPoint corners[3];

        float GetStrength() const { return std::max(std::max(corners[0].strength, corners[1].strength), corners[2].strength); }
        RadarSpot GetMiddle() const { return (corners[0].spot + corners[1].spot + corners[2].spot) * (1.0f / 3.0f); }
        bool IsOnGround(float zGround) const
        {
            return corners[0].spot.z == zGround && corners[1].spot.z == zGround && corners[2].spot.z == zGround;
        }
        float GetSide(const RadarSpot& a, const RadarSpot& b, float x, float y) const { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); }
        bool CoversFromAbove(float x, float y) const
        {
            const float s1 = GetSide(corners[0].spot, corners[1].spot, x, y), s2 = GetSide(corners[1].spot, corners[2].spot, x, y);
            const float s3 = GetSide(corners[2].spot, corners[0].spot, x, y);
            return (s1 > 0.0f && s2 > 0.0f && s3 > 0.0f) || (s1 < 0.0f && s2 < 0.0f && s3 < 0.0f);
        }
    };

    // As the engine's: x, y, z and how strong it is
    struct Vertex
    {
        float x, y, z, u, v, r, g, b, a;
    };

    struct Screen
    {
        RadarBodies bodies;
        std::vector<Vertex> vertices;
        std::vector<unsigned short> corners;

        void Draw(const Eyes& eyes, const RadarCamera& camera, float zGround = 0.0f, float seconds = 1.0f / 60.0f)
        {
            bodies.Update(eyes, camera, zGround, RadarLook(), seconds);
            bodies.GetPoints(vertices, corners, Vertex{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 0.5f, 0.75f, 0.0f });
        }

        RadarPoint GetPoint(int i) const { return { { vertices[i].x, vertices[i].y, vertices[i].z }, vertices[i].a }; }

        std::vector<Piece> GetPieces(bool bGround) const
        {
            CHECK(bodies.cCorners % 3 == 0);
            std::vector<Piece> pieces;
            bool bAllThere = bodies.cPoints <= (int)vertices.size() && bodies.cCorners <= (int)corners.size() && bodies.iFirstSkin <= bodies.cPoints;
            for (int i = 0; i < bodies.cCorners && bAllThere; i += 3)
            {
                Piece piece;
                int cGround = 0;
                for (int j = 0; j < 3; ++j)
                {
                    bAllThere = bAllThere && corners[i + j] < bodies.cPoints;
                    if (bAllThere)
                        piece.corners[j] = GetPoint(corners[i + j]);
                    cGround += corners[i + j] < bodies.iFirstSkin;
                }
                bAllThere = bAllThere && (cGround == 0 || cGround == 3);
                if ((cGround == 3) == bGround)
                    pieces.push_back(piece);
            }
            CHECK(bAllThere);
            return pieces;
        }
    };

    std::vector<Piece> GetSkins(const Eyes& eyes, const RadarCamera& camera)
    {
        Screen screen;
        screen.Draw(eyes, camera);
        return screen.GetPieces(false);
    }

    std::vector<Piece> GetGround(const Eyes& eyes, const RadarCamera& camera, float zGround = 0.0f)
    {
        Screen screen;
        screen.Draw(eyes, camera, zGround);
        return screen.GetPieces(true);
    }

    // How far a point is from the skin of the body that it's nearest to, as a part of how far that eye sees
    float GetOffSkin(const Eyes& eyes, const RadarSpot& spot)
    {
        float nearest = 1.0e9f;
        for (const RadarEye& eye : eyes)
            nearest = std::min(nearest, std::fabs(GetRadarBorder(eye, spot)) / eye.range);
        return nearest;
    }

    // Ships fly ahead and turn, and what has no way back stays
    void Fly(Eyes& eyes, float seconds, float speed, float turn)
    {
        for (RadarEye& eye : eyes)
        {
            if (eye.backX == 0.0f && eye.backY == 0.0f && eye.backZ == 0.0f)
                continue;
            eye.x -= eye.backX * speed * seconds;
            eye.y -= eye.backY * speed * seconds;
            eye.z -= eye.backZ * speed * seconds;
            const float cosine = std::cos(turn * seconds), sine = std::sin(turn * seconds), x = eye.backX;
            eye.backX = cosine * x - sine * eye.backY;
            eye.backY = sine * x + cosine * eye.backY;
        }
    }

    Eyes MakeMany(unsigned seed, int cEyes)
    {
        std::mt19937 random(seed);
        const auto any = [&](float from, float to) { return std::uniform_real_distribution<float>(from, to)(random); };
        Eyes eyes;
        for (int i = 0; i < cEyes; ++i)
        {
            const float x = any(-6000.0f, 6000.0f), y = any(-6000.0f, 6000.0f), z = any(-1200.0f, 1200.0f), range = any(500.0f, 4000.0f);
            const RadarSpot back = { any(-1.0f, 1.0f), any(-1.0f, 1.0f), any(-1.0f, 1.1f) };
            eyes.push_back(i % 2 ? Ball(x, y, z, range) : Ship(x, y, z, range, back));
        }
        return eyes;
    }
}

TEST_SUITE("RadarShapes")
{
    TEST_CASE("a base sees as far all around, and a ship a quarter as far behind itself, above and below too")
    {
        const RadarEye base = Ball(100.0f, 200.0f, 300.0f, 1000.0f);
        for (const RadarSpot& way : { RadarSpot{ 1.0f, 0.0f, 0.0f }, RadarSpot{ 0.0f, -1.0f, 0.0f }, RadarSpot{ 0.0f, 0.0f, 1.0f } })
        {
            const RadarSpot middle = { 100.0f, 200.0f, 300.0f };
            CHECK((GetRadarBorder(base, middle + way * 999.0f) < 0.0f));
            CHECK((GetRadarBorder(base, middle + way * 1001.0f) > 0.0f));
        }

        const RadarEye ship = Ship(0.0f, 0.0f, 0.0f, 1000.0f, { 0.0f, 0.0f, 1.0f });     // it flies down
        CHECK((GetRadarBorder(ship, { 0.0f, 0.0f, -999.0f }) < 0.0f));
        CHECK((GetRadarBorder(ship, { 999.0f, 0.0f, 0.0f }) < 0.0f));
        CHECK((GetRadarBorder(ship, { 0.0f, 0.0f, 249.0f }) < 0.0f));
        CHECK((GetRadarBorder(ship, { 0.0f, 0.0f, 251.0f }) > 0.0f));
    }

    TEST_CASE("the skin lies where the radar ends, and its line where the eye passes it by")
    {
        const RadarCamera camera = Camera();
        const RadarSpot backs[] = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.2f, 0.1f }, { -0.3f, 1.0f, 0.4f }, { 0.1f, -1.0f, -0.2f }, { 0.0f, 0.3f, 1.0f }, { 0.0f, 0.1f, -1.0f } };
        for (const RadarSpot& back : backs)
        {
            const RadarEye eye = back * back > 0.0f ? Ship(500.0f, -900.0f, 400.0f, 3000.0f, back) : Ball(500.0f, -900.0f, 400.0f, 3000.0f);
            const RadarLook look;
            float farthestOff = 0.0f, worstPass = 0.0f;
            int cRim = 0;
            for (const Piece& piece : GetSkins({ eye }, camera))
            {
                for (const RadarPoint& corner : piece.corners)
                {
                    farthestOff = std::max(farthestOff, std::fabs(GetRadarBorder(eye, corner.spot)));
                    if (corner.strength != look.rim)
                        continue;
                    // The way on from there along the line of sight stays outside, and so does the way back
                    ++cRim;
                    const RadarSpot sight = corner.spot - camera.position;
                    const RadarSpot step = sight * (200.0f / std::sqrt(sight * sight));
                    worstPass = std::min(worstPass, std::min(GetRadarBorder(eye, corner.spot + step), GetRadarBorder(eye, corner.spot - step)));
                }
            }
            CHECK((farthestOff < 1.0f));
            CHECK((cRim > 100));
            CHECK((worstPass > -1.0f));
        }
    }

    TEST_CASE("where bodies overlap they are one")
    {
        const RadarCamera camera = Camera();
        for (unsigned seed = 1; seed <= 20; ++seed)
        {
            const Eyes eyes = MakeMany(seed, 12);
            const RadarLook look;
            int cSkin = 0, cInside = 0;
            for (const Piece& piece : GetSkins(eyes, camera))
            {
                ++cSkin;
                for (const RadarPoint& corner : piece.corners)
                {
                    // The straight pieces of a round body lie a little inside of it, near its line hardly at all. So a point can be inside
                    // of its own body, and never of another one too
                    const auto countDeeper = [&](float than) {
                        return std::count_if(eyes.begin(), eyes.end(), [&](const RadarEye& eye) { return GetRadarBorder(eye, corner.spot) < than; });
                    };
                    if (countDeeper(-3.0f) > 1 || (corner.strength >= look.rimInside && countDeeper(-25.0f) > 0))
                        ++cInside;
                }
            }
            CHECK((cSkin > 100));
            CHECK(cInside == 0);
        }
    }

    TEST_CASE("a body inside another one, or at the same place, adds nothing")
    {
        const RadarCamera camera = Camera();
        const RadarEye base = Ball(0.0f, 0.0f, 0.0f, 4000.0f), fighter = Ship(1000.0f, 500.0f, 200.0f, 800.0f, { 1.0f, 0.0f, 0.0f });
        const size_t cAlone = GetSkins({ base }, camera).size(), cGroundAlone = GetGround({ base }, camera).size();
        CHECK(GetSkins({ fighter, base }, camera).size() == cAlone);
        CHECK(GetSkins({ base, base, base }, camera).size() == cAlone);
        CHECK(GetSkins({ fighter, fighter }, camera).size() == GetSkins({ fighter }, camera).size());
        CHECK(GetGround({ fighter, base }, camera).size() == cGroundAlone);
        CHECK(GetGround({ base, base, base }, camera).size() == cGroundAlone);

        // but a ship doesn't see everything around itself that is as near as what it sees ahead
        const RadarEye scout = Ship(0.0f, 0.0f, 0.0f, 3000.0f, { 1.0f, 0.0f, 0.0f });
        RadarShapes shapes;
        shapes.SetEyes({ scout, Ball(1500.0f, 0.0f, 0.0f, 500.0f), Ball(100.0f, 0.0f, 0.0f, 500.0f), Ball(0.0f, 0.0f, 0.0f, 0.0f) });
        CHECK(shapes.GetEyes().size() == 2);
    }

    TEST_CASE("the ground is lit once wherever a body cuts it, and nowhere else")
    {
        const RadarCamera camera = Camera();
        const RadarLook look;
        for (unsigned seed = 1; seed <= 20; ++seed)
        {
            const Eyes eyes = MakeMany(seed, 12);
            const float zGround = seed % 2 ? 0.0f : -300.0f;
            std::vector<Piece> ground;
            bool bOnGround = true;
            for (const Piece& piece : GetGround(eyes, camera, zGround))
            {
                bOnGround = bOnGround && piece.IsOnGround(zGround);
                if (piece.GetStrength() == look.ground)     // and not the line around it
                    ground.push_back(piece);
            }
            CHECK(bOnGround);
            CHECK_FALSE(ground.empty());
            int cWrong = 0, cSpots = 0;
            std::mt19937 random(seed);
            for (int i = 0; i < 400; ++i)
            {
                const auto any = [&]() { return std::uniform_real_distribution<float>(-8000.0f, 8000.0f)(random); };
                const RadarSpot spot = { any(), any(), zGround };
                float border = 1.0e9f, nearest = 1.0e9f;
                for (const RadarEye& eye : eyes)
                {
                    const float each = GetRadarBorder(eye, spot);
                    border = std::min(border, each);
                    nearest = std::min(nearest, std::fabs(each));
                }
                if (nearest < 60.0f)
                    continue;   // a round line is drawn with straight pieces
                ++cSpots;
                const auto covers = [&](const Piece& piece) { return piece.CoversFromAbove(spot.x, spot.y); };
                if (std::count_if(ground.begin(), ground.end(), covers) != (border < 0.0f ? 1 : 0))
                    ++cWrong;
            }
            CHECK((cSpots > 150));
            CHECK((cWrong <= cSpots / 100));
        }
    }

    TEST_CASE("there is no crack in the ground where two overlap")
    {
        for (unsigned seed = 1; seed <= 20; ++seed)
        {
            Eyes eyes = MakeMany(seed, 24);
            eyes.erase(std::remove_if(eyes.begin(), eyes.end(), [](const RadarEye& eye) { return eye.backX != 0.0f; }), eyes.end());
            const std::vector<Piece> pieces = GetGround(eyes, Camera());
            std::mt19937 random(seed);
            int cDark = 0, cSpots = 0;
            for (const RadarEye& eye : eyes)
            {
                const float wide = std::sqrt(std::max(eye.range * eye.range - eye.z * eye.z, 0.0f));
                for (int i = 0; i < 40 && wide > 200.0f; ++i)
                {
                    // just inside of one, and well inside of another one
                    const float angle = std::uniform_real_distribution<float>(0.0f, 6.28f)(random);
                    const RadarSpot spot = { eye.x + (wide - 10.0f) * std::cos(angle), eye.y + (wide - 10.0f) * std::sin(angle), 0.0f };
                    if (std::none_of(eyes.begin(), eyes.end(), [&](const RadarEye& other) { return GetRadarBorder(other, spot) < -100.0f; }))
                        continue;
                    ++cSpots;
                    cDark += std::none_of(pieces.begin(), pieces.end(), [&](const Piece& piece) { return piece.CoversFromAbove(spot.x, spot.y); });
                }
            }
            CHECK((cSpots > 20));
            CHECK((cDark <= cSpots / 25));
        }
    }

    TEST_CASE("a body high above the ground doesn't light it")
    {
        const auto countGround = [](const RadarEye& eye) {
            return GetGround({ eye }, Camera()).size();
        };
        CHECK(countGround(Ball(0.0f, 0.0f, 990.0f, 1000.0f)) > 0);
        CHECK(countGround(Ball(0.0f, 0.0f, 1010.0f, 1000.0f)) == 0);
        CHECK(countGround(Ball(0.0f, 0.0f, -1010.0f, 1000.0f)) == 0);
        CHECK(countGround(Ship(0.0f, 0.0f, 900.0f, 1000.0f, { 0.0f, 0.0f, 1.0f })) > 0);        // it looks down at it
        CHECK(countGround(Ship(0.0f, 0.0f, 900.0f, 1000.0f, { 0.0f, 0.0f, -1.0f })) == 0);      // it looks up
        CHECK(countGround(Ship(0.0f, 0.0f, 240.0f, 1000.0f, { 0.0f, 0.0f, -1.0f })) > 0);
    }

    TEST_CASE("a body that the camera is in has no skin, and its light on the ground stays")
    {
        RadarCamera camera = Camera();
        camera.nearest = 5.0f;
        const RadarEye around = Ball(0.0f, -16000.0f, 10000.0f, 12000.0f), away = Ball(0.0f, 0.0f, 0.0f, 4000.0f);
        CHECK(GetSkins({ around }, camera).empty());
        CHECK_FALSE(GetGround({ around }, camera).empty());
        CHECK_FALSE(GetSkins({ away }, camera).empty());
    }

    TEST_CASE("nothing is cut off because it's nearer or farther than the rest of the sector")
    {
        RadarCamera camera = Camera();
        const Eyes eyes = { Ball(0.0f, 0.0f, 0.0f, 5000.0f), Ball(4000.0f, 1000.0f, 500.0f, 3000.0f) };
        camera.nearest = 1.0f;
        camera.farthest = 1.0e6f;
        const auto getAll = [&]() {
            std::vector<Piece> pieces = GetSkins(eyes, camera);
            const std::vector<Piece> ground = GetGround(eyes, camera);
            pieces.insert(pieces.end(), ground.begin(), ground.end());
            return pieces;
        };
        const std::vector<Piece> all = getAll();
        const float limits[][2] = { { 18500.0f, 1.0e6f }, { 1.0f, 21500.0f }, { 18500.0f, 21500.0f } };
        for (const auto& each : limits)
        {
            camera.nearest = each[0];
            camera.farthest = each[1];
            const std::vector<Piece> between = getAll();
            CHECK(all.size() == between.size());
            float farthestOff = 0.0f, nearest = 1.0e9f, farthest = 0.0f;
            for (size_t i = 0; i < all.size() && i < between.size(); ++i)
            {
                for (int j = 0; j < 3; ++j)
                {
                    const RadarSpot before = all[i].corners[j].spot - camera.position, after = between[i].corners[j].spot - camera.position;
                    const float depth = -(after * camera.back), scale = -(before * camera.back) / depth;
                    const RadarSpot off = before - after * scale;
                    farthestOff = std::max(farthestOff, std::sqrt(off * off));
                    nearest = std::min(nearest, depth);
                    farthest = std::max(farthest, depth);
                }
            }
            CHECK((farthestOff < 1.0f));     // it looks the same
            CHECK((nearest > camera.nearest));
            CHECK((farthest < camera.farthest));
        }
    }

    TEST_CASE("a full sector stays small enough to draw")
    {
        for (unsigned seed = 1; seed <= 10; ++seed)
        {
            Screen screen;
            screen.Draw(MakeMany(seed, 45), Camera());
            CHECK((3 * screen.GetPieces(true).size() > 300));
            CHECK((3 * screen.GetPieces(false).size() > 300));
            CHECK((screen.bodies.cPoints < 8000));
        }
        // and far too many don't break anything
        Screen screen;
        Eyes eyes;
        for (int i = 0; i < 2500; ++i)
            eyes.push_back(Ball(300.0f * (i % 50) - 7500.0f, 300.0f * (i / 50) - 7500.0f, 0.0f, 100.0f));
        screen.Draw(eyes, Camera());
        CHECK(screen.bodies.GetEyeCount() == eyes.size());
        CHECK((screen.bodies.cPoints > 50000));
        CHECK((screen.bodies.cPoints < 65536));

        screen.Draw({}, Camera());
        CHECK(screen.bodies.cPoints == 0);
        CHECK(screen.bodies.cCorners == 0);
    }

    TEST_CASE("only the place and the strength of a vertex are written")
    {
        Screen screen;
        screen.Draw({ Ball(0.0f, 0.0f, 0.0f, 3000.0f) }, Camera());
        REQUIRE(screen.bodies.cPoints > 0);
        bool bColors = true;
        for (int i = 0; i < screen.bodies.cPoints; ++i)
            bColors = bColors && screen.vertices[i].r == 0.25f && screen.vertices[i].g == 0.5f && screen.vertices[i].b == 0.75f;
        CHECK(bColors);
    }

    TEST_CASE("nothing is made again while nothing moves, or only what nobody would see")
    {
        Eyes eyes = MakeMany(3, 12);
        RadarCamera camera = Camera();
        Screen screen;
        screen.Draw(eyes, camera);
        const int cMade = screen.bodies.GetMade();
        CHECK(cMade == 24);
        for (int i = 0; i < 60; ++i)
        {
            camera.pixels = 2700.0f * (1.0f + 1.0e-6f * (i % 5));     // the engine works them out anew in every frame
            camera.nearest = 1000.0f + i;
            camera.farthest = 40000.0f - i;
            eyes[0].x += 0.01f;
            screen.Draw(eyes, camera);
        }
        CHECK(screen.bodies.GetMade() == cMade);

        // a probe alone looks the same from all sides
        Screen alone;
        const Eyes probe = { Ball(0.0f, 0.0f, 500.0f, 1500.0f) };
        for (int i = 0; i < 60; ++i)
        {
            const float angle = 0.02f * i, side = std::sin(angle), front = std::cos(angle);
            camera.position = { 16000.0f * side, -16000.0f * front, 14000.0f };
            camera.back = { std::sqrt(0.5f) * side, -std::sqrt(0.5f) * front, std::sqrt(0.5f) };
            alone.Draw(probe, camera);
        }
        CHECK(alone.bodies.GetMade() == 2);
        // because its line goes on lying where the eye passes it by
        int cRim = 0;
        float worstPass = 0.0f;
        for (int i = alone.bodies.iFirstSkin; i < alone.bodies.cPoints; ++i)
        {
            const RadarPoint point = alone.GetPoint(i);
            if (point.strength < RadarLook().rim)
                continue;
            const RadarSpot sight = point.spot - camera.position, step = sight * (200.0f / std::sqrt(sight * sight));
            worstPass = std::min(worstPass, std::min(GetRadarBorder(probe[0], point.spot + step), GetRadarBorder(probe[0], point.spot - step)));
            ++cRim;
        }
        CHECK((cRim > 10));
        CHECK((worstPass > -1.0f));
    }

    TEST_CASE("between two times that it's made, a body flies and turns along with its ship")
    {
        const RadarCamera camera = Camera();
        for (const RadarSpot& back : { RadarSpot{ 1.0f, 0.0f, 0.0f }, RadarSpot{ 0.3f, -1.0f, 0.4f }, RadarSpot{ -0.2f, 0.5f, -0.8f } })
        {
            Eyes eyes = { Ship(100.0f, 200.0f, 0.0f, 3000.0f, back) };
            Screen screen;
            screen.Draw(eyes, camera);
            const int cMade = screen.bodies.GetMade(), cPoints = screen.bodies.cPoints;
            for (int i = 0; i < 10; ++i)
            {
                Fly(eyes, 0.05f, 200.0f, 1.0f);
                screen.Draw(eyes, camera, 0.0f, 0.0001f);   // too early to make anything
            }
            CHECK(screen.bodies.GetMade() == cMade);
            CHECK(screen.bodies.cPoints == cPoints);
            float farthestOff = 0.0f;
            for (int i = screen.bodies.iFirstSkin; i < screen.bodies.cPoints; ++i)
                farthestOff = std::max(farthestOff, GetOffSkin(eyes, screen.GetPoint(i).spot));
            CHECK((farthestOff < 0.001f));
            bool bOnGround = true;
            float farthestLine = 0.0f;
            for (const Piece& piece : screen.GetPieces(true))
            {
                bOnGround = bOnGround && piece.IsOnGround(0.0f);
                if (piece.GetStrength() == RadarLook().groundLine)
                    farthestLine = std::max(farthestLine, GetOffSkin(eyes, piece.corners[0].spot));
            }
            CHECK(bOnGround);
            if (back.z == 0.0f)     // a ship that climbs changes its cut, and that isn't only a turn
                CHECK((farthestLine < 0.02f));
        }
    }

    TEST_CASE("a ship turns back, or turns while pointing nearly straight up")
    {
        const RadarCamera camera = Camera();
        for (const RadarSpot& back : { RadarSpot{ 1.0f, 0.0f, 0.0f }, RadarSpot{ 0.2f, 0.0f, -1.0f } })
        {
            Eyes eyes = { Ship(0.0f, 0.0f, 500.0f, 3000.0f, back) };
            Screen screen;
            screen.Draw(eyes, camera);
            eyes[0].backX = -eyes[0].backX;
            screen.Draw(eyes, camera);
            REQUIRE_FALSE(screen.GetPieces(false).empty());
            REQUIRE_FALSE(screen.GetPieces(true).empty());
            float farthestOff = 0.0f, farthestLine = 0.0f;
            for (int i = screen.bodies.iFirstSkin; i < screen.bodies.cPoints; ++i)
                farthestOff = std::max(farthestOff, GetOffSkin(eyes, screen.GetPoint(i).spot));
            for (const Piece& piece : screen.GetPieces(true))
                if (piece.GetStrength() == RadarLook().groundLine)
                    farthestLine = std::max(farthestLine, GetOffSkin(eyes, piece.corners[0].spot));
            CHECK((farthestOff < 0.001f));
            CHECK((farthestLine < 0.02f));
        }
    }

    TEST_CASE("a ship moves just far enough for its radar to reach the ground or leave it")
    {
        const RadarCamera camera = Camera();
        for (float height : { 751.0f, 749.0f })
        {
            Eyes eyes = { Ship(0.0f, 0.0f, height, 3000.0f, { 0.0f, 0.0f, -1.0f }) };
            Screen screen;
            screen.Draw(eyes, camera);
            CHECK(screen.GetPieces(true).empty() == (height > 750.0f));
            eyes[0].z = 1500.0f - height;
            screen.Draw(eyes, camera);
            CHECK(screen.GetPieces(true).empty() == (eyes[0].z > 750.0f));
        }

        Screen high;
        Eyes eyes = { Ship(0.0f, 0.0f, 5000.0f, 3000.0f, { 0.0f, 0.0f, -1.0f }) };
        for (int i = 0; i < 60; ++i)
        {
            high.Draw(eyes, camera);
            eyes[0].z += 2.0f;
        }
        CHECK(high.bodies.GetMade() == 2);
    }

    TEST_CASE("in a sector where everything flies, few are made at once and the picture stays right")
    {
        for (unsigned seed = 1; seed <= 5; ++seed)
        {
            Eyes eyes = MakeMany(seed, 20);
            const RadarCamera camera = Camera();
            Screen screen;
            screen.Draw(eyes, camera);
            int cMostMade = 0, cAllDeep = 0, cAll = 0;
            float farthestOff = 0.0f;
            for (int i = 0; i < 240; ++i)
            {
                Fly(eyes, 1.0f / 60.0f, 150.0f, 0.5f);
                const int cMade = screen.bodies.GetMade();
                screen.Draw(eyes, camera);
                cMostMade = std::max(cMostMade, screen.bodies.GetMade() - cMade);
                REQUIRE_FALSE(screen.GetPieces(true).empty());
                REQUIRE_FALSE(screen.GetPieces(false).empty());
                for (int iPoint = screen.bodies.iFirstSkin; iPoint < screen.bodies.cPoints; ++iPoint)
                {
                    const RadarPoint point = screen.GetPoint(iPoint);
                    ++cAll;
                    if (point.strength >= RadarLook().rimInside)
                        farthestOff = std::max(farthestOff, GetOffSkin(eyes, point.spot));
                    // 100 are about 13 pixels
                    const auto isDeep = [&](const RadarEye& eye) { return GetRadarBorder(eye, point.spot) < -std::max(100.0f, 0.1f * eye.range); };
                    cAllDeep += std::any_of(eyes.begin(), eyes.end(), isDeep);
                }
            }
            CHECK((cMostMade > 0));
            CHECK((cMostMade <= 10));
            CHECK((farthestOff < 0.02f));    // the straight pieces of a round body
            CHECK((cAllDeep <= cAll / 800));
        }
    }

    TEST_CASE("a match can be long")
    {
        const RadarCamera camera = Camera();
        Eyes eyes = { Ball(0.0f, 0.0f, 0.0f, 3000.0f), Ship(2500.0f, 0.0f, 0.0f, 3000.0f, { 1.0f, 0.0f, 0.0f }) };
        Screen screen;
        const auto isSkinDeep = [&]() {
            int cDeep = 0;
            for (int i = screen.bodies.iFirstSkin; i < screen.bodies.cPoints; ++i)
                cDeep += std::any_of(eyes.begin(), eyes.end(), [&](const RadarEye& eye) { return GetRadarBorder(eye, screen.GetPoint(i).spot) < -200.0f; });
            return cDeep > 0;
        };
        // it turns back and forth until it has come as far as a ship that flies for hours
        for (int i = 0; i < 400; ++i)
        {
            eyes[1].backX = -eyes[1].backX;
            screen.Draw(eyes, camera);
        }
        CHECK_FALSE(isSkinDeep());
        for (int i = 0; i < 200; ++i)
        {
            eyes[1].x -= 5.0f;
            screen.Draw(eyes, camera);
        }
        CHECK_FALSE(isSkinDeep());
    }

    TEST_CASE("one that comes or goes, or sees farther now, shows at once")
    {
        const RadarCamera camera = Camera();
        const RadarEye base = Ball(-3000.0f, 0.0f, 0.0f, 2500.0f), probe = Ball(3000.0f, 0.0f, 0.0f, 1500.0f), other = Ball(2000.0f, 3000.0f, 0.0f, 1500.0f);
        Screen screen;
        const auto shows = [&](const Eyes& eyes) {
            Screen fresh;
            fresh.Draw(eyes, camera);
            screen.Draw(eyes, camera, 0.0f, 0.0001f);
            bool bSame = screen.bodies.cPoints == fresh.bodies.cPoints && screen.bodies.cCorners == fresh.bodies.cCorners;
            for (int i = 0; i < screen.bodies.cPoints && bSame; ++i)
                bSame = screen.vertices[i].x == fresh.vertices[i].x && screen.vertices[i].y == fresh.vertices[i].y && screen.vertices[i].z == fresh.vertices[i].z;
            return bSame;
        };
        CHECK(shows({ base }));
        CHECK(shows({ base, probe }));
        CHECK(shows({ base, other }));      // one goes and another one comes in the same moment
        RadarEye better = other;
        better.range = 2000.0f;
        CHECK(shows({ base, better }));
        CHECK(shows({ better }));
    }

    TEST_CASE("a ship that comes out of a base's space shows, and so does the base when the camera leaves it")
    {
        RadarCamera camera = Camera();
        Eyes eyes = { Ball(0.0f, 0.0f, 0.0f, 3000.0f), Ship(2000.0f, 0.0f, 0.0f, 600.0f, { -1.0f, 0.0f, 0.0f }) };
        Screen screen;
        screen.Draw(eyes, camera);
        // it comes out after two seconds. When it's out by 60, which is about 8 pixels, it shows
        for (int i = 0; i < 138; ++i)
        {
            Fly(eyes, 1.0f / 60.0f, 200.0f, 0.0f);
            screen.Draw(eyes, camera);
        }
        float farthestOut = 0.0f;
        for (int i = screen.bodies.iFirstSkin; i < screen.bodies.cPoints; ++i)
            farthestOut = std::max(farthestOut, GetRadarBorder(eyes[0], screen.GetPoint(i).spot));
        CHECK((farthestOut > 20.0f));

        Eyes around = { Ball(0.0f, -16000.0f, 14000.0f, 2000.0f) };
        screen.Draw(around, camera);
        CHECK(screen.GetPieces(false).empty());
        camera.position.y -= 3000.0f;
        screen.Draw(around, camera);
        CHECK_FALSE(screen.GetPieces(false).empty());
        camera.position.y += 3000.0f;
        screen.Draw(around, camera);
        CHECK(screen.GetPieces(false).empty());
    }
}
