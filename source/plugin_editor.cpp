#include "plugin_editor.h"
#include "BinaryData.h"
#include "sprites.h"

using namespace juce;

namespace
{
    const Colour panelFill   { 0xff2a2d33 };
    const Colour panelEdge   { 0xff5d6370 };
    const Colour labelText   { 0xffe4e6ea };
    const Colour hintText    { 0xffb4bac4 };
    const Colour accentBlue  { 0xff4da6ff };
    const Colour tanFill         { 0xffcdb98f };
    const Colour tanDark     { 0xff8a7a62 };

    void drawPanel(Graphics& g, Rectangle<float> r)
    {
        g.setColour(panelFill);
        g.fillRoundedRectangle(r, 3.0f);
        g.setColour(panelEdge);
        g.drawRoundedRectangle(r.reduced(0.75f), 3.0f, 1.5f);
    }

    void drawTanButton(Graphics& g, Rectangle<float> r)
    {
        g.setColour(tanDark);
        g.fillRect(r);
        g.setColour(tanFill.withAlpha(0.35f));
        g.fillRect(r.reduced(2.0f).removeFromTop(r.getHeight() * 0.4f));
        g.setColour(Colour(0xff3a3326));
        g.drawRect(r, 1.5f);
    }

    void drawFace(Graphics& g, const AffineTransform& t, int n, std::function<Colour(int, int)> cell)
    {
        const float step = 1.0f / (float) n;
        Graphics::ScopedSaveState state(g);
        Path face;
        face.addRectangle(0.0f, 0.0f, 1.0f, 1.0f);
        g.reduceClipRegion(face, t);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
            {
                Path p;
                p.addRectangle((float) i * step, (float) j * step, step * 1.04f, step * 1.04f);
                g.setColour(cell(i, j));
                g.fillPath(p, t);
            }
    }

    void drawJukebox(Graphics& g, const Image& top, const Image& side)
    {
        const Point<float> T { 194, 103 }, L { 79, 156 }, R { 309, 156 }, B { 194, 209 };
        const float h = 132.0f;

        auto texels = [](const Image& img, float shade)
        {
            return [&img, shade](int i, int j) { return img.getPixelAt(i, j).darker(shade); };
        };

        drawFace(g, AffineTransform(R.x - T.x, L.x - T.x, T.x, R.y - T.y, L.y - T.y, T.y), 16,
                 [&top](int i, int j) { return top.getPixelAt(j, i); });
        drawFace(g, AffineTransform(B.x - L.x, 0.0f, L.x, B.y - L.y, h, L.y), 16, texels(side, 0.25f));
        drawFace(g, AffineTransform(R.x - B.x, 0.0f, B.x, R.y - B.y, h, B.y), 16, texels(side, 0.45f));
    }

    const Rectangle<int> jukeboxArea { 78, 102, 234, 242 };

    template <typename Draw>
    Image renderSmooth(Rectangle<int> area, float scale, Draw&& draw)
    {
        constexpr int ss = 4;
        const int w = roundToInt((float) area.getWidth() * scale), h = roundToInt((float) area.getHeight() * scale);
        Image big(Image::ARGB, w * ss, h * ss, true);
        {
            Graphics bg(big);
            bg.addTransform(AffineTransform::translation((float) -area.getX(), (float) -area.getY())
                                .scaled((float) w * ss / (float) area.getWidth(), (float) h * ss / (float) area.getHeight()));
            draw(bg);
        }
        Image small(Image::ARGB, w, h, true);
        const Image::BitmapData src(big, Image::BitmapData::readOnly);
        Image::BitmapData dst(small, Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                uint32 a = 0, r = 0, gr = 0, b = 0;
                for (int dy = 0; dy < ss; ++dy)
                    for (int dx = 0; dx < ss; ++dx)
                    {
                        const auto* p = reinterpret_cast<const PixelARGB*>(src.getPixelPointer(x * ss + dx, y * ss + dy));
                        a += p->getAlpha(); r += p->getRed(); gr += p->getGreen(); b += p->getBlue();
                    }
                reinterpret_cast<PixelARGB*>(dst.getPixelPointer(x, y))->setARGB((uint8) (a / (ss * ss)), (uint8) (r / (ss * ss)),
                                                                                 (uint8) (gr / (ss * ss)), (uint8) (b / (ss * ss)));
            }
        return small;
    }

    Colour spriteTexel(const Sprite& s, int x, int y)
    {
        const char c = s.rows[y * (s.size + 1) + x];
        if (c == '.')
            return Colours::transparentBlack;
        static const String key("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
        return Colour((uint32) (0xff000000u | (uint32) String(s.palette + key.indexOfChar(c) * 7, 6).getHexValue32()));
    }

    Colour tinted(Colour c, Colour tint)
    {
        return Colour((uint8) (c.getRed() * tint.getRed() / 255), (uint8) (c.getGreen() * tint.getGreen() / 255),
                      (uint8) (c.getBlue() * tint.getBlue() / 255), c.getAlpha());
    }

    void drawSprite(Graphics& g, const Sprite& s, float x, float y, float px,
                    Colour tint = Colours::white, float alpha = 1.0f)
    {
        for (int ty = 0; ty < s.size; ++ty)
            for (int tx = 0; tx < s.size; ++tx)
            {
                const auto c = spriteTexel(s, tx, ty);
                if (c.getAlpha() == 0)
                    continue;
                g.setColour(tinted(c, tint).withMultipliedAlpha(alpha));
                g.fillRect(x + (float) tx * px, y + (float) ty * px, px, px);
            }
    }

    void fillTexel(Graphics& g, Point<float> o, Point<float> a, Point<float> b, Colour c)
    {
        if (c.getAlpha() == 0)
            return;
        const auto a2 = a * 1.06f, b2 = b * 1.06f;
        Path p;
        p.addQuadrilateral(o.x, o.y, o.x + a2.x, o.y + a2.y, o.x + a2.x + b2.x, o.y + a2.y + b2.y, o.x + b2.x, o.y + b2.y);
        g.setColour(c);
        g.fillPath(p);
    }

    const Rectangle<int> redstoneArea { -6, 295, 186, 105 };

    void drawRedstoneAndLever(Graphics& g, bool on)
    {
        const Point<float> u { 2.87f, 1.32f };
        const Point<float> dustStart { 32.0f, 372.0f }, dustEnd { 154.0f, 315.0f };
        constexpr int dustLen = 40;
        const auto along = (dustEnd - dustStart) / (float) dustLen;

        if (on)
        {
            Path line;
            line.startNewSubPath(dustStart);
            line.lineTo(dustEnd);
            Path band;
            PathStrokeType(9.0f, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath(band, line);
            DropShadow(Colour(0xffff2a1a).withAlpha(0.85f), 14, {}).drawForPath(g, band);
        }

        const Colour dustRed(255, 28, 28);
        for (int k = 0; k < dustLen; ++k)
        {
            int centre = 8, hits = 0, sum = 0;
            for (int x = 4; x < 12; ++x)
                if (spriteTexel(sprite_dustLine, x, k % 16).getAlpha() > 0 || spriteTexel(sprite_dustLine1, x, (k + 5) % 16).getAlpha() > 0)
                    { sum += x; ++hits; }
            if (hits > 0)
                centre = roundToInt((float) sum / (float) hits);

            static constexpr int beadRadius[] = { 1, 2, 2, 1 };
            const unsigned bead = ((unsigned) (k / 4) * 2654435761u) >> 28;
            const int r = beadRadius[k % 4] + (bead % 3 == 0 ? 1 : 0) - (k % 4 == 0 && bead % 2 ? 1 : 0);
            const int shift = (int) (bead % 3) - 1;
            for (int x = centre + shift - r; x <= centre + shift + r; ++x)
            {
                const unsigned hash = ((unsigned) (k * 31 + x * 17)) * 2654435761u >> 24;
                if (std::abs(x - centre - shift) == r && r > 1 && hash % 3 == 0)
                    continue;
                auto c = spriteTexel(sprite_dustLine, x, k % 16);
                if (c.getAlpha() == 0)
                    c = spriteTexel(sprite_dustLine1, x, (k + 5) % 16);
                Colour col = hash % 4 == 0 ? Colour(0xff7a0a10)
                           : c.getAlpha() > 0 ? tinted(c, dustRed)
                           : (hash % 5 == 0 ? Colour(0xffff4040) : Colour(0xffd81820));
                if (! on)
                    col = col.darker(1.4f);
                fillTexel(g, dustStart + along * (float) k + u * (float) (x - 8.5f), u, along, col);
            }
        }

        const Sprite& leverSprite = on ? sprite_leverRender : sprite_leverOffRender;
        Image lever(Image::ARGB, leverSprite.size, leverSprite.size, true);
        {
            Graphics lg(lever);
            drawSprite(lg, leverSprite, 0.0f, 0.0f, 1.0f);
        }
        Graphics::ScopedSaveState state(g);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImageTransformed(lever, AffineTransform::translation(0.0f, 341.0f));
    }

    static_assert(std::size(discs) == (size_t) numDiscStyles);
    constexpr int numDiscs = (int) std::size(discs);

    const Rectangle<float> discShelf(418, 278, 520, 230);
    const AffineTransform sceneZoom = AffineTransform::scale(1.15f, 1.15f, 20.0f, 130.0f).translated(0.0f, 30.0f);
    const Point<float> jukeboxSlot = Point<float>(194.0f, 150.0f).transformedBy(sceneZoom);
    const Rectangle<float> jukeboxOnScreen = jukeboxArea.toFloat().transformedBy(sceneZoom);

    const Rectangle<float> generateButton { 358.0f, 174.0f, 244.0f, 44.0f };
    const Rectangle<float> midiButton { 616.0f, 174.0f, 236.0f, 44.0f };
    const Point<float> suggestionCentre { 826.0f, 140.0f };

    Point<float> discSlotCentre(int k)
    {
        return { discShelf.getX() + 47.0f + (float) (k % 6) * 85.0f, discShelf.getY() + 40.0f + (float) (k / 6) * 75.0f };
    }

    Image discImageCache[numDiscs];
    float discImageScale = 0.0f;

    void releaseDiscImages()
    {
        for (auto& im : discImageCache)
            im = {};
        discImageScale = 0.0f;
    }

    const Image& discImage(int k, float scale)
    {
        auto& cache = discImageCache;
        float& cachedScale = discImageScale;
        if (cachedScale != scale)
        {
            for (auto& im : cache)
                im = {};
            cachedScale = scale;
        }
        if (cache[k].isNull())
        {
            const Sprite& sprite = *discs[k];
            Image pixels(Image::ARGB, 16, 16, true);
            {
                Graphics pg(pixels);
                drawSprite(pg, sprite, 0.0f, 0.0f, 1.0f);
            }
            cache[k] = renderSmooth({ 0, 0, 48, 48 }, scale, [&](Graphics& dg)
            {
                dg.setImageResamplingQuality(Graphics::lowResamplingQuality);
                dg.drawImageTransformed(pixels, AffineTransform::scale(3.0f));
            });
        }
        return cache[k];
    }

    void drawDisc(Graphics& g, int k, Point<float> c, float size = 58.0f, float alpha = 1.0f, float angle = 0.0f)
    {
        const float s = size / 45.0f;
        Graphics::ScopedSaveState state(g);
        g.addTransform(AffineTransform::rotation(angle, c.x, c.y));
        g.setOpacity(alpha);
        g.drawImage(discImage(k, 2.0f * g.getInternalContext().getPhysicalPixelScaleFactor()),
                    Rectangle<float>(48.0f * s, 48.0f * s).withPosition(c.x - 22.5f * s, c.y - 22.5f * s));
    }

    void drawDiscShelf(Graphics& g, int inJukebox, const std::vector<int>& flying)
    {
        g.setColour(Colour(0xff8c7f6e));
        g.fillRect(discShelf);
        g.setColour(Colour(0xff4d4337));
        g.drawRect(discShelf, 2.0f);

        for (int k = 0; k < numDiscs; ++k)
        {
            const auto c = discSlotCentre(k);
            if (k == inJukebox || std::find(flying.begin(), flying.end(), k) != flying.end())
            {
                g.setColour(Colour(0xffefe6d4));
                const auto r = Rectangle<float>(48, 42).withCentre(c);
                const float dash[] = { 2.0f, 3.0f };
                g.drawDashedLine({ r.getTopLeft(), r.getTopRight() }, dash, 2);
                g.drawDashedLine({ r.getBottomLeft(), r.getBottomRight() }, dash, 2);
                g.drawDashedLine({ r.getTopLeft(), r.getBottomLeft() }, dash, 2);
                g.drawDashedLine({ r.getTopRight(), r.getBottomRight() }, dash, 2);
                continue;
            }
            drawDisc(g, k, c);
        }
    }

    void drawPixelText(Graphics&, const String&, float, float, float, Colour, float = 0.0f);
    float pixelTextWidth(const String&, float);
    float snappedTexel(Graphics&, float);

    void drawDiscTag(Graphics& g, int k, Point<float> c)
    {
        const String name(discStyles[k].name);
        const auto tag = Rectangle<float>(pixelTextWidth(name, snappedTexel(g, 1.5f)) + 10.0f, 18.0f).withCentre({ c.x, c.y - 34.0f });
        g.setColour(Colour(0xe0202228));
        g.fillRect(tag);
        g.setColour(Colour(0xff5d6370));
        g.drawRect(tag, 1.0f);
        drawPixelText(g, name, tag.getX(), tag.getY() + 2.0f, 1.5f, Colour(0xffe4e6ea), tag.getWidth());
    }

    using Glyph = std::array<const char*, 8>;
    const Glyph* glyph(juce_wchar c)
    {
        static const std::map<juce_wchar, Glyph> glyphs = {
            { 'A', { ".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#" } },
            { 'B', { "####.", "#...#", "####.", "#...#", "#...#", "#...#", "####." } },
            { 'C', { ".###.", "#...#", "#....", "#....", "#....", "#...#", ".###." } },
            { 'D', { "####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####." } },
            { 'E', { "#####", "#....", "###..", "#....", "#....", "#....", "#####" } },
            { 'F', { "#####", "#....", "###..", "#....", "#....", "#....", "#...." } },
            { 'G', { ".####", "#....", "#..##", "#...#", "#...#", "#...#", ".###." } },
            { 'H', { "#...#", "#...#", "#####", "#...#", "#...#", "#...#", "#...#" } },
            { 'I', { "###", ".#.", ".#.", ".#.", ".#.", ".#.", "###" } },
            { 'J', { "....#", "....#", "....#", "....#", "....#", "#...#", ".###." } },
            { 'K', { "#...#", "#..#.", "###..", "#..#.", "#...#", "#...#", "#...#" } },
            { 'L', { "#....", "#....", "#....", "#....", "#....", "#....", "#####" } },
            { 'M', { "#...#", "##.##", "#.#.#", "#...#", "#...#", "#...#", "#...#" } },
            { 'N', { "#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#" } },
            { 'O', { ".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." } },
            { 'P', { "####.", "#...#", "####.", "#....", "#....", "#....", "#...." } },
            { 'Q', { ".###.", "#...#", "#...#", "#...#", "#...#", "#..#.", ".##.#" } },
            { 'R', { "####.", "#...#", "####.", "#...#", "#...#", "#...#", "#...#" } },
            { 'S', { ".####", "#....", ".###.", "....#", "....#", "#...#", ".###." } },
            { 'T', { "#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.." } },
            { 'U', { "#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." } },
            { 'V', { "#...#", "#...#", "#...#", "#...#", ".#.#.", ".#.#.", "..#.." } },
            { 'W', { "#...#", "#...#", "#...#", "#...#", "#.#.#", "##.##", "#...#" } },
            { 'X', { "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#", "#...#" } },
            { 'Y', { "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#..", "..#.." } },
            { 'Z', { "#####", "....#", "...#.", "..#..", ".#...", "#....", "#####" } },
            { 'a', { ".....", ".....", ".###.", "....#", ".####", "#...#", ".####" } },
            { 'b', { "#....", "#....", "#.##.", "##..#", "#...#", "#...#", "####." } },
            { 'c', { ".....", ".....", ".###.", "#...#", "#....", "#...#", ".###." } },
            { 'd', { "....#", "....#", ".##.#", "#..##", "#...#", "#...#", ".####" } },
            { 'e', { ".....", ".....", ".###.", "#...#", "#####", "#....", ".####" } },
            { 'f', { "..##", ".#..", "####", ".#..", ".#..", ".#..", ".#.." } },
            { 'g', { ".....", ".....", ".####", "#...#", "#...#", ".####", "....#", "####." } },
            { 'h', { "#....", "#....", "#.##.", "##..#", "#...#", "#...#", "#...#" } },
            { 'i', { "#", ".", "#", "#", "#", "#", "#" } },
            { 'j', { "....#", ".....", "....#", "....#", "....#", "#...#", "#...#", ".###." } },
            { 'k', { "#...", "#...", "#..#", "#.#.", "##..", "#.#.", "#..#" } },
            { 'l', { "#.", "#.", "#.", "#.", "#.", "#.", ".#" } },
            { 'm', { ".....", ".....", "##.#.", "#.#.#", "#.#.#", "#...#", "#...#" } },
            { 'n', { ".....", ".....", "####.", "#...#", "#...#", "#...#", "#...#" } },
            { 'o', { ".....", ".....", ".###.", "#...#", "#...#", "#...#", ".###." } },
            { 'p', { ".....", ".....", "#.##.", "##..#", "#...#", "####.", "#....", "#...." } },
            { 'q', { ".....", ".....", ".##.#", "#..##", "#...#", ".####", "....#", "....#" } },
            { 'r', { ".....", ".....", "#.##.", "##..#", "#....", "#....", "#...." } },
            { 's', { ".....", ".....", ".####", "#....", ".###.", "....#", "####." } },
            { 't', { ".#.", ".#.", "###", ".#.", ".#.", ".#.", "..#" } },
            { 'u', { ".....", ".....", "#...#", "#...#", "#...#", "#...#", ".####" } },
            { 'v', { ".....", ".....", "#...#", "#...#", "#...#", ".#.#.", "..#.." } },
            { 'w', { ".....", ".....", "#...#", "#...#", "#.#.#", "#.#.#", ".####" } },
            { 'x', { ".....", ".....", "#...#", ".#.#.", "..#..", ".#.#.", "#...#" } },
            { 'y', { ".....", ".....", "#...#", "#...#", "#...#", ".####", "....#", "####." } },
            { 'z', { ".....", ".....", "#####", "...#.", "..#..", ".#...", "#####" } },
            { '0', { ".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###." } },
            { '1', { "..#..", ".##..", "..#..", "..#..", "..#..", "..#..", "#####" } },
            { '2', { ".###.", "#...#", "....#", "..##.", ".#...", "#...#", "#####" } },
            { '3', { ".###.", "#...#", "....#", "..##.", "....#", "#...#", ".###." } },
            { '4', { "...##", "..#.#", ".#..#", "#...#", "#####", "....#", "....#" } },
            { '5', { "#####", "#....", "####.", "....#", "....#", "#...#", ".###." } },
            { '6', { "..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###." } },
            { '7', { "#####", "#...#", "....#", "...#.", "..#..", "..#..", "..#.." } },
            { '8', { ".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###." } },
            { '9', { ".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.." } },
            { '-', { ".....", ".....", ".....", "#####" } },
            { '<', { "...#", "..#.", ".#..", "#...", ".#..", "..#.", "...#" } },
            { '>', { "#...", ".#..", "..#.", "...#", "..#.", ".#..", "#..." } },
            { '.', { ".", ".", ".", ".", ".", ".", "#" } },
            { ',', { ".", ".", ".", ".", ".", ".", "#", "#" } },
            { ':', { ".", "#", ".", ".", ".", ".", "#" } },
            { '!', { "#", "#", "#", "#", "#", ".", "#" } },
            { '/', { "....#", "...#.", "...#.", "..#..", ".#...", ".#...", "#...." } },
            { ' ', { "..." } },
        };
        const auto it = glyphs.find(c);
        return it == glyphs.end() ? nullptr : &it->second;
    }

    int glyphAdvance(juce_wchar c) { const auto* gl = glyph(c); return (gl ? (int) std::strlen((*gl)[0]) : 3) + 1; }

    float pixelTextWidth(const String& text, float px)
    {
        int w = 0;
        for (auto c : text)
            w += glyphAdvance(c);
        return (float) (w - 1) * px;
    }

    void drawPixelTextTexels(Graphics& g, const String& text, float x, float y, float px, Colour colour)
    {
        const Colour shadow((uint8) (colour.getRed() / 4), (uint8) (colour.getGreen() / 4), (uint8) (colour.getBlue() / 4));
        for (const auto& pass : { std::pair<float, Colour> { px, shadow }, { 0.0f, colour } })
        {
            g.setColour(pass.second);
            float cx = x + pass.first;
            for (auto c : text)
            {
                if (const auto* rows = glyph(c))
                    for (int r = 0; r < 8 && (*rows)[r] != nullptr; ++r)
                        for (int col = 0; (*rows)[r][col] != 0; ++col)
                            if ((*rows)[r][col] == '#')
                                g.fillRect(cx + (float) col * px, y + pass.first + (float) r * px, px, px);
                cx += (float) glyphAdvance(c) * px;
            }
        }
    }

    float snappedTexel(Graphics& g, float px)
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        return jmax(1.0f, std::round(px * scale)) / scale;
    }

    void drawPixelText(Graphics& g, const String& text, float x, float y, float px, Colour colour, float centreWidth)
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        px = snappedTexel(g, px);
        if (centreWidth > 0.0f)
            x += (centreWidth - pixelTextWidth(text, px)) * 0.5f;
        drawPixelTextTexels(g, text, std::round(x * scale) / scale, std::round(y * scale) / scale, px, colour);
    }

    StringArray wrapPixelText(const String& text, float px, float maxWidth)
    {
        StringArray lines;
        String line;
        for (const auto& word : StringArray::fromTokens(text, " ", {}))
        {
            const auto tryLine = line.isEmpty() ? word : line + " " + word;
            if (line.isNotEmpty() && pixelTextWidth(tryLine, px) > maxWidth)
            {
                lines.add(line);
                line = word;
            }
            else
                line = tryLine;
        }
        lines.add(line);
        return lines;
    }
}

JukeboxEditor::JukeboxEditor(JukeboxProcessor& p)
    : AudioProcessorEditor(&p),
      proc(p)
{
    notesSeen = p.notesStarted.load();

    topTexture = ImageCache::getFromMemory(BinaryData::jukebox_top_png, BinaryData::jukebox_top_pngSize);
    sideTexture = ImageCache::getFromMemory(BinaryData::jukebox_side_png, BinaryData::jukebox_side_pngSize);

    setSize(880 + leftPad + rightShift, 550);
    startTimerHz(30);
}

static int discForSong(const song::Plan& plan)
{
    return plan.numParts > 0 ? plan.disc : -1;
}

void JukeboxEditor::timerCallback()
{
    constexpr float dt = 1.0f / 30.0f;

    const int disc = discInJukebox();
    const int started = proc.notesStarted.load();
    int toSpawn = jmin(3, started - notesSeen);
    notesSeen = started;
    spawnClock += dt;
    if (proc.outputLevel.load() > 0.001f && spawnClock >= 0.4f)
        toSpawn = jmax(toSpawn, 1);
    if (disc < 0 || ! flights.empty())
        toSpawn = 0;
    for (int i = 0; i < toSpawn; ++i)
    {
        spawnClock = 0.0f;
        const Colour label(discStyles[disc].colour);
        notes.push_back({ { 178.0f + rng.nextFloat() * 16.0f - 8.0f, 118.0f + rng.nextFloat() * 6.0f },
                          { rng.nextFloat() * 16.0f - 8.0f, -50.0f - rng.nextFloat() * 15.0f },
                          0.0f,
                          Colour::fromHSV(label.getHue() + rng.nextFloat() * 0.06f - 0.03f,
                                          label.getSaturation() > 0.2f ? 0.6f + rng.nextFloat() * 0.3f : 0.05f,
                                          0.9f + rng.nextFloat() * 0.1f, 1.0f) });
    }

    const bool hadNotes = ! notes.empty();
    for (auto& n : notes)
    {
        n.age += dt;
        n.pos += n.vel * dt;
    }
    notes.erase(std::remove_if(notes.begin(), notes.end(), [](const Note& n) { return n.age >= noteLife; }),
                notes.end());

    for (auto& f : flights)
        f.t += dt / 0.8f;
    const bool flew = ! flights.empty();
    flights.erase(std::remove_if(flights.begin(), flights.end(), [](const DiscFlight& f) { return f.t >= 1.0f; }), flights.end());

    const int key = proc.songKey.load(), section = proc.songSection.load();
    if (key != shownKey || section != shownSection || (midiStatusUntil != 0 && Time::getMillisecondCounter() >= midiStatusUntil))
    {
        shownKey = key;
        shownSection = section;
        if (Time::getMillisecondCounter() >= midiStatusUntil)
            midiStatusUntil = 0;
        repaint();
    }
    if (proc.lastSong != songShown)
    {
        songShown = proc.lastSong;
        songSuggestion = discForSong(proc.currentSong());
        repaint();
    }
    if (leverShown() != redstoneDrawnOn || discInJukebox() != discDrawn || suggestedDisc() != suggestionDrawn)
        repaint();
    else if (flew)
        repaint();
    else if (dragDisc >= 0)
        repaint();
    else if (hadNotes)
        repaint(0, 0, 420 + leftPad, 350);
}

JukeboxEditor::~JukeboxEditor()
{
    stopTimer();
    releaseDiscImages();
}

void JukeboxEditor::paint(Graphics& g)
{
    if (background.getWidth() != getWidth() || background.getHeight() != getHeight())
    {
        struct Stop { float y; uint32 left, right; };
        static constexpr Stop stops[] = { { 18, 0xff343947, 0xff363c4d }, { 72, 0xff3e4658, 0xff3f4a5e },
                                           { 126, 0xff455065, 0xff45526b }, { 180, 0xff485871, 0xff4a5d78 },
                                           { 234, 0xff4f617b, 0xff4f698e }, { 288, 0xff536985, 0xff53719a },
                                           { 342, 0xff566c8c, 0xff57759f }, { 396, 0xff586f92, 0xff58759d },
                                           { 450, 0xff597196, 0xff58759d }, { 558, 0xff5e749b, 0xff5d7aa2 } };
        auto at = [](float y, bool right)
        {
            const auto pick = [right](const Stop& s)
            {
                const Colour c(right ? s.right : s.left);
                return Colour((uint8) (c.getRed() * 0.6f), (uint8) (c.getGreen() * 0.62f), (uint8) (c.getBlue() * 0.7f));
            };
            if (y <= stops[0].y) return pick(stops[0]);
            for (size_t i = 1; i < std::size(stops); ++i)
                if (y <= stops[i].y)
                    return pick(stops[i - 1]).interpolatedWith(pick(stops[i]), (y - stops[i - 1].y) / (stops[i].y - stops[i - 1].y));
            return pick(stops[std::size(stops) - 1]);
        };
        background = Image(Image::RGB, getWidth(), getHeight(), false);
        Graphics bg(background);
        for (int y = 0; y < getHeight(); ++y)
        {
            bg.setGradientFill(ColourGradient(at((float) y, false), (float) leftPad + 30.0f, 0.0f,
                                              at((float) y, true), (float) leftPad + 210.0f, 0.0f, false));
            bg.fillRect(0, y, getWidth(), 1);
        }
        const float w = (float) getWidth(), h = (float) getHeight();
        bg.setGradientFill(ColourGradient(Colours::black.withAlpha(0.92f), w, h * 0.45f,
                                          Colours::transparentBlack, w * 0.3f, h * 0.6f, false));
        bg.fillAll();
    }
    g.drawImageAt(background, 0, 0);
    g.addTransform(AffineTransform::translation((float) leftPad, 0.0f));

    {
        Graphics::ScopedSaveState zoomed(g);
        g.addTransform(sceneZoom);
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const bool on = leverShown();
        redstoneDrawnOn = on;
        auto& [cachedScale, redstoneImages, jukeboxImage] = proc.editorImages;
        if (cachedScale != scale)
        {
            redstoneImages[0] = redstoneImages[1] = jukeboxImage = {};
            cachedScale = scale;
        }
        if (redstoneImages[on].isNull())
            redstoneImages[on] = renderSmooth(redstoneArea, scale, [on](Graphics& rg) { drawRedstoneAndLever(rg, on); });
        if (jukeboxImage.isNull())
            jukeboxImage = renderSmooth(jukeboxArea, scale, [this](Graphics& jg) { drawJukebox(jg, topTexture, sideTexture); });
        g.drawImage(redstoneImages[on], redstoneArea.toFloat());
        g.drawImage(jukeboxImage, jukeboxArea.toFloat());

        for (const auto& n : notes)
        {
            const float alpha = jlimit(0.0f, 1.0f, (noteLife - n.age) / (noteLife * 0.4f));
            drawSprite(g, sprite_note, n.pos.x, n.pos.y, 4.0f, n.colour, alpha);
        }
    }

    std::vector<int> flying;
    for (const auto& f : flights)
        flying.push_back(f.disc);
    if (dragDisc >= 0)
        flying.push_back(dragDisc);
    drawDiscShelf(g, discInJukebox(), flying);
    discDrawn = discInJukebox();

    for (const auto& f : flights)
    {
        const float u = f.inserting ? f.t : 1.0f - f.t;
        const Point<float> above { jukeboxSlot.x, jukeboxSlot.y - 42.0f };
        const float spin = f.inserting ? 1.0f : -1.0f;
        constexpr float grown = 130.0f, atSlot = 84.0f;
        if (u < 0.2f)
        {
            const float v = u / 0.2f, e = v * v * (3.0f - 2.0f * v);
            drawDisc(g, f.disc, f.from, 58.0f + (grown - 58.0f) * e);
        }
        else if (u < 0.75f)
        {
            const float v = (u - 0.2f) / 0.55f, e = v * v * (3.0f - 2.0f * v);
            drawDisc(g, f.disc, f.from + (above - f.from) * e + Point<float>(0.0f, -50.0f * std::sin(e * MathConstants<float>::pi)),
                     grown - (grown - atSlot) * e, 1.0f, spin * 0.7f * std::sin(e * MathConstants<float>::pi));
        }
        else
        {
            const float w = (u - 0.75f) / 0.25f;
            drawDisc(g, f.disc, above + (jukeboxSlot - above) * w, atSlot - 24.0f * w, 1.0f - w);
        }
    }

    if (dragDisc >= 0)
        drawDisc(g, dragDisc, dragPos, jukeboxOnScreen.contains(dragPos) ? 64.0f : 58.0f);
    else if (hoverDisc >= 0 && flights.empty())
        drawDiscTag(g, hoverDisc, discSlotCentre(hoverDisc));

    g.addTransform(AffineTransform::translation((float) rightShift, 0.0f));

    drawPixelText(g, "JUKEBOX", 345.0f, 42.0f, 4.0f, labelText, 520.0f);
    drawPixelText(g, "generate a song, drop a disc in for its sound", 345.0f, 80.0f, 1.0f, hintText, 520.0f);
    drawPanel(g, { 345, 114, 520, 150 });
    {
        static const char* const bigNote[7] = { "...###", "...#.#", "...#..", "...#..", ".###..", "####..", ".##..." };
        g.setColour(accentBlue);
        const float t = snappedTexel(g, 2.0f);
        for (int r = 0; r < 7; ++r)
            for (int c = 0; c < 6; ++c)
                if (bigNote[r][c] == '#')
                    g.fillRect(358.0f + (float) c * t, 126.0f + (float) r * t, t, t);
        const int disc = discInJukebox();
        drawPixelText(g, disc >= 0 ? discStyles[disc].name : "- NO DISC -", 380.0f, 126.0f, 2.0f, accentBlue);
        drawPixelText(g, disc >= 0 ? discStyles[disc].blurb : plainPiano.blurb, 358.0f, 152.0f, 1.0f, hintText);
        suggestionDrawn = suggestedDisc();
        if (suggestionDrawn >= 0)
        {
            drawDisc(g, suggestionDrawn, suggestionCentre, 44.0f);
            if (hoverSuggestion && flights.empty())
                drawDiscTag(g, suggestionDrawn, suggestionCentre);
        }
    }
    drawTanButton(g, generateButton);
    drawPixelText(g, "GENERATE SONG", generateButton.getX(), generateButton.getY() + 15.0f, 2.0f, labelText, generateButton.getWidth());
    drawTanButton(g, midiButton);
    drawPixelText(g, "DRAG SONG", midiButton.getX(), midiButton.getY() + 15.0f, 2.0f, labelText, midiButton.getWidth());
    {
        const int key = proc.songKey.load(), section = proc.songSection.load();
        const auto current = proc.currentSong();
        String info = String(song::noteNames[key % 12]) + (key < 12 ? " MAJOR" : " MINOR");
        if (current.numParts > 0)
        {
            const int seconds = roundToInt(current.seconds());
            info << " - " << seconds / 60 << ":" << String(seconds % 60).paddedLeft('0', 2) << " SONG";
        }
        if (section >= 0)
            info << " - " << song::kindNames[section];
        drawPixelText(g, Time::getMillisecondCounter() < midiStatusUntil ? midiStatus : info, 358.0f, 234.0f, 1.5f,
                      Time::getMillisecondCounter() < midiStatusUntil ? accentBlue : labelText);
    }
}

void JukeboxEditor::resized() {}

int JukeboxEditor::suggestedDisc() const
{
    return songSuggestion;
}

bool JukeboxEditor::leverShown() const
{
    return proc.gateShown.load();
}

bool JukeboxEditor::haveSong()
{
    if (proc.lastSong.existsAsFile())
        return true;
    midiStatus = "GENERATE A SONG FIRST";
    midiStatusUntil = Time::getMillisecondCounter() + 3000;
    repaint();
    return false;
}

int JukeboxEditor::discInJukebox() const
{
    return roundToInt(proc.apvts.getRawParameterValue("disc")->load()) - 1;
}

void JukeboxEditor::setDisc(int disc)
{
    auto* p = proc.apvts.getParameter("disc");
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1((float) (disc + 1)));
    p->endChangeGesture();
}

int JukeboxEditor::shelfDiscAt(Point<float> pos) const
{
    for (int k = 0; k < numDiscs; ++k)
        if (k != discInJukebox() && Rectangle<float>(60, 42).withCentre(discSlotCentre(k)).contains(pos))
            return k;
    return -1;
}

void JukeboxEditor::insertDisc(int disc, Point<float> from)
{
    const int current = discInJukebox();
    if (current >= 0)
        flights.push_back({ current, 0.0f, false, discSlotCentre(current) });
    flights.push_back({ disc, 0.0f, true, from });
    setDisc(disc);
    discDrawn = disc;
}

void JukeboxEditor::mouseMove(const MouseEvent& e)
{
    const auto pos = e.position - Point<float>((float) leftPad, 0.0f);
    const int over = shelfDiscAt(pos);
    if (over != hoverDisc)
    {
        hoverDisc = over;
        repaint();
    }
    const auto right = pos - Point<float>((float) rightShift, 0.0f);
    const bool onSuggestion = suggestedDisc() >= 0 && right.getDistanceFrom(suggestionCentre) < 22.0f;
    if (onSuggestion != hoverSuggestion)
    {
        hoverSuggestion = onSuggestion;
        repaint();
    }
    const bool clickable = over >= 0
                           || (discInJukebox() >= 0 && jukeboxOnScreen.contains(pos))
                           || midiButton.contains(right) || generateButton.contains(right);
    setMouseCursor(clickable ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void JukeboxEditor::mouseExit(const MouseEvent&)
{
    hoverDisc = -1;
    hoverSuggestion = false;
    repaint();
}

void JukeboxEditor::mouseDrag(const MouseEvent& e)
{
    if (midiDragArmed && e.getDistanceFromDragStart() > 4)
    {
        midiDragArmed = false;
        if (haveSong())
            DragAndDropContainer::performExternalDragDropOfFiles({ proc.lastSong.getFullPathName() }, false, this);
        return;
    }
    if (dragDisc < 0)
        return;
    dragPos = e.position - Point<float>((float) leftPad, 0.0f);
    dragMoved = dragMoved || e.getDistanceFromDragStart() > 4;
    setMouseCursor(MouseCursor::DraggingHandCursor);
}

void JukeboxEditor::mouseUp(const MouseEvent& e)
{
    if (std::exchange(midiDragArmed, false))
    {
        if (haveSong())
            proc.lastSong.revealToUser();
        return;
    }
    if (dragDisc < 0)
        return;
    const int disc = std::exchange(dragDisc, -1);
    const auto pos = e.position - Point<float>((float) leftPad, 0.0f);
    if (! dragMoved)
        insertDisc(disc, discSlotCentre(disc));
    else if (jukeboxOnScreen.contains(pos))
        insertDisc(disc, pos);
    hoverDisc = -1;
    repaint();
}

void JukeboxEditor::mouseDown(const MouseEvent& e)
{
    const auto pos = e.position - Point<float>((float) leftPad, 0.0f);
    if (flights.empty())
    {
        if (const int k = shelfDiscAt(pos); k >= 0)
        {
            dragDisc = k;
            dragPos = pos;
            dragMoved = false;
            return;
        }
        const int current = discInJukebox();
        if (current >= 0 && jukeboxOnScreen.contains(pos))
        {
            flights.push_back({ current, 0.0f, false, discSlotCentre(current) });
            setDisc(-1);
            discDrawn = -1;
            return;
        }
    }

    const auto right = pos - Point<float>((float) rightShift, 0.0f);
    if (midiButton.contains(right))
        midiDragArmed = true;
    else if (generateButton.contains(right))
    {
        proc.generateSong();
        midiStatusUntil = 0;
        repaint();
    }
}
