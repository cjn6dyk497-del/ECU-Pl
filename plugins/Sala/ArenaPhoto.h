#pragma once

// Fundo fotográfico dos cenários: uma imagem calculada antes, adaptada na hora às medidas e aos
// materiais da sala. A câmera fica sempre no mesmo ponto relativo da sala; assim, esticar a sala
// equivale a esticar a imagem em torno do ponto de fuga, sem precisar de profundidade. Esticar
// demais deforma os móveis: staged() diz até onde o desenho acompanha as medidas.
//
//   <key>.jpg      imagem do lugar com as medidas e os materiais do preset do cenário
//   <key>-luz.jpg  luz que chega às superfícies, linear: sRGB (luz / lightRange)
//   <key>-id.png   R = parede, G = piso, B = teto; preto = móvel
//
// Onde há móveis e instrumentos soltos (LooseInfo.h), eles não esticam: a sala é esticada vazia e
// cada grupo volta por cima, inteiro, do tamanho certo e no ponto do piso em que estava.
//   <key>-vazio.jpg  o lugar sem os soltos; aí a luz e o id também são sem eles
//   <key>-solto.png  R = quanto é objeto, G = grupo x 20, B = sombra e reflexo em volta (128 = nada)

#include "ArenaCamera.h"
#include "LooseInfo.h"
#include "PhotoTextures.h"
#include "SalaPresets.h"

#include <cstring>
#include <map>

#if SALA_PHOTOS
namespace SalaPhotos // gerado pelo juce_add_binary_data
{
extern const char* getNamedResource (const char* resourceNameUTF8, int& dataSizeInBytes);
}
#endif

namespace sala::photo
{
constexpr double lightRange = 4.0;  // especificação das imagens
constexpr double windowFocal = 0.62; // a mesma lente do resto da cena
constexpr float edgeU = 0.992f;      // tangente até onde a imagem vale, na horizontal

// Substituível nos testes; por padrão, o que foi embutido no plugin. Nome sem extensão nem hífen.
using Loader = juce::MemoryBlock (*) (const juce::String& resource);
inline juce::MemoryBlock embedded (const juce::String& resource)
{
#if SALA_PHOTOS
    int size = 0;
    if (const auto* data = SalaPhotos::getNamedResource (resource.toRawUTF8(), size); data != nullptr && size > 0)
        return { data, static_cast<std::size_t> (size) };
#endif
    juce::ignoreUnused (resource);
    return {};
}
inline Loader& loader()
{
    static Loader current = embedded;
    return current;
}

// Medidas e materiais com que a imagem foi feita: os do preset do cenário.
inline const Params& original (const Arena& arena)
{
    static const auto all = [] {
        std::vector<Params> out;
        for (const auto& a : allArenas())
        {
            const auto* preset = findPreset (utf8 (a.preset));
            out.push_back (preset != nullptr ? paramsOf (*preset) : Params());
        }
        return out;
    }();
    const auto& list = allArenas();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (&arena == &list[i])
            return all[i];
    return all[static_cast<std::size_t> (juce::jmax (0, findArena (arena.key)))];
}

inline Vec3 originalEye (const Params& p)
{
    const double back = juce::jlimit (1.7, 5.0, 0.3 * p.length + 0.7);
    return { 0.5 * p.width, juce::jmin (0.97 * p.length, listenerPosition (p).y + back), juce::jlimit (1.35, 2.4, 0.45 * p.height) };
}

struct Raster
{
    int w = 0, h = 0;
    std::vector<juce::uint8> px; // r, g, b, sobra
};

// O que fica disponível para a janela sem abrir os arquivos de novo.
struct Summary
{
    static constexpr int across = 48, down = 32;
    std::array<float, across * down> light {}; // claridade da imagem, 0..1
    bool ready = false;

    // Para iluminar os objetos: o que se vê e a luz que chega, em linear. Só com a imagem inteira aberta.
    std::array<Rgb, across * down> colours {}, arriving {};
    bool lit = false;
};

struct Photo
{
    std::vector<Raster> levels; // cada um com metade do anterior
    std::vector<Raster> bare, loose; // sem os soltos; e onde eles estão. Vazios se o cenário não tem
    Raster id;
    struct Light // log2 da luz em 1/512 de ponto
    {
        int w = 0, h = 0;
        std::vector<juce::uint16> px;
    };
    Light light;
    Summary summary;

    bool isValid() const { return ! levels.empty(); }
    bool canRepaint() const { return ! id.px.empty() && ! light.px.empty(); }
};

namespace detail
{
    inline bool decode (const juce::String& resource, Raster& out)
    {
        const auto data = loader() (resource);
        if (data.getSize() == 0)
            return false;
        const auto image = juce::ImageFileFormat::loadFrom (data.getData(), data.getSize());
        if (! image.isValid())
            return false;
        // No Mac, a imagem nativa vem sempre em ARGB, mesmo quando se pede RGB, e a ordem dos canais é outra.
        const juce::Image::BitmapData d (image, juce::Image::BitmapData::readOnly);
        if (d.pixelFormat != juce::Image::RGB && d.pixelFormat != juce::Image::ARGB)
            return false;
        const bool four = d.pixelFormat == juce::Image::ARGB;
        const int red = four ? static_cast<int> (juce::PixelARGB::indexR) : static_cast<int> (juce::PixelRGB::indexR);
        const int green = four ? static_cast<int> (juce::PixelARGB::indexG) : static_cast<int> (juce::PixelRGB::indexG);
        const int blue = four ? static_cast<int> (juce::PixelARGB::indexB) : static_cast<int> (juce::PixelRGB::indexB);
        out.w = d.width;
        out.h = d.height;
        out.px.resize (static_cast<std::size_t> (out.w) * static_cast<std::size_t> (out.h) * 4);
        auto* to = out.px.data();
        for (int y = 0; y < d.height; ++y)
        {
            const auto* p = d.getLinePointer (y);
            for (int x = 0; x < d.width; ++x, p += d.pixelStride, to += 4)
            {
                to[0] = p[red];
                to[1] = p[green];
                to[2] = p[blue];
                to[3] = 0;
            }
        }
        return true;
    }

    inline Raster halved (const Raster& a)
    {
        Raster out;
        out.w = juce::jmax (1, a.w / 2);
        out.h = juce::jmax (1, a.h / 2);
        out.px.resize (static_cast<std::size_t> (out.w) * static_cast<std::size_t> (out.h) * 4);
        for (int y = 0; y < out.h; ++y)
        {
            const auto* p = a.px.data() + static_cast<std::size_t> (2 * y) * static_cast<std::size_t> (a.w) * 4;
            const auto* q = a.h > 1 ? p + a.w * 4 : p;
            auto* to = out.px.data() + static_cast<std::size_t> (y) * static_cast<std::size_t> (out.w) * 4;
            for (int i = 0; i < out.w * 4; ++i)
            {
                const int x = (i / 4) * 8 + (i & 3);
                to[i] = static_cast<juce::uint8> ((p[x] + p[x + 4] + q[x] + q[x + 4] + 2) >> 2);
            }
        }
        return out;
    }

    inline float logOf (float light) // 2^-10 .. 2^3
    {
        return juce::jlimit (0.0f, 6655.0f, (std::log2 (juce::jmax (light, 1.0e-3f)) + 10.0f) * 512.0f);
    }

    // Luz por superfície: com metade da resolução, sem o relevo fino do material antigo (juntas,
    // frestas) nem a borda dos móveis.
    inline void readLight (const Raster& a, Photo& out)
    {
        std::array<float, 256> linear {};
        for (int i = 0; i < 256; ++i)
        {
            const float s = static_cast<float> (i) / 255.0f;
            linear[static_cast<std::size_t> (i)] = static_cast<float> (lightRange) * (s <= 0.04045f ? s / 12.92f : std::pow ((s + 0.055f) / 1.055f, 2.4f));
        }
        const int cell = juce::jmax (1, juce::roundToInt (a.w / 500.0)), w = juce::jmax (2, a.w / cell), h = juce::jmax (2, a.h / cell);
        const auto count = static_cast<std::size_t> (w) * static_cast<std::size_t> (h);
        using Tone = std::array<float, 3>;
        std::vector<Tone> tone (count);
        std::vector<signed char> kind (count, -1); // parede, piso, teto; -1 = móvel
        const Raster& id = out.id;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const auto to = static_cast<std::size_t> (y * w + x);
                if (! id.px.empty())
                {
                    const auto* q = id.px.data() + (static_cast<std::size_t> ((2 * y + 1) * id.h / (2 * h)) * static_cast<std::size_t> (id.w) + static_cast<std::size_t> ((2 * x + 1) * id.w / (2 * w))) * 4;
                    const int most = juce::jmax (q[0], q[1], q[2]);
                    if (most > 200)
                        kind[to] = static_cast<signed char> (most == q[0] ? 0 : (most == q[1] ? 1 : 2));
                }
                Rgb sum;
                for (int j = 0; j < cell; ++j)
                    for (int i = 0; i < cell; ++i)
                    {
                        const auto* q = a.px.data() + (static_cast<std::size_t> (y * cell + j) * static_cast<std::size_t> (a.w) + static_cast<std::size_t> (x * cell + i)) * 4;
                        sum = sum + Rgb { linear[q[0]], linear[q[1]], linear[q[2]] };
                    }
                const auto l = toFilm (sum * (1.0f / static_cast<float> (cell * cell)));
                tone[to] = { logOf (l.r), logOf (l.g), logOf (l.b) };
            }

        // Uma passada numa direção, só entre pontos da mesma superfície. mode: 0 máximo, 1 mínimo, 2 média.
        std::vector<Tone> next (count);
        const auto sweep = [&] (int step, int radius, int mode) {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const auto to = static_cast<std::size_t> (y * w + x);
                    const int at = step == 1 ? x : y, length = step == 1 ? w : h;
                    const auto surface = kind[to];
                    Tone best = tone[to];
                    if (surface >= 0)
                    {
                        float n = 1.0f;
                        for (int k = juce::jmax (-radius, -at); k <= juce::jmin (radius, length - 1 - at); ++k)
                        {
                            const auto from = static_cast<std::size_t> (static_cast<std::ptrdiff_t> (to) + k * step);
                            if (k == 0 || kind[from] != surface)
                                continue;
                            const auto& other = tone[from];
                            for (std::size_t c = 0; c < 3; ++c)
                                best[c] = mode == 0 ? juce::jmax (best[c], other[c]) : (mode == 1 ? juce::jmin (best[c], other[c]) : best[c] + other[c]);
                            n += 1.0f;
                        }
                        if (mode == 2)
                            for (auto& c : best)
                                c /= n;
                    }
                    next[to] = best;
                }
            tone.swap (next);
        };
        for (int mode : { 0, 1 })
        {
            sweep (1, 4, mode);
            sweep (w, 4, mode);
        }
        sweep (1, 2, 2);
        sweep (w, 2, 2);

        // Os móveis recebem a luz dos vizinhos, para a borda não puxar a cor deles.
        for (int pass = 0; pass < 4; ++pass)
        {
            auto grown = kind;
            for (int y = 1; y < h - 1; ++y)
                for (int x = 1; x < w - 1; ++x)
                {
                    const auto to = static_cast<std::size_t> (y * w + x);
                    if (kind[to] >= 0)
                        continue;
                    for (int step : { 1, -1, w, -w })
                        if (const auto from = static_cast<std::size_t> (static_cast<std::ptrdiff_t> (to) + step); kind[from] >= 0)
                        {
                            tone[to] = tone[from];
                            grown[to] = kind[from];
                            break;
                        }
                }
            kind.swap (grown);
        }

        out.light.w = w;
        out.light.h = h;
        out.light.px.resize (count * 4);
        for (std::size_t i = 0; i < count; ++i)
            for (std::size_t c = 0; c < 3; ++c)
                out.light.px[i * 4 + c] = static_cast<juce::uint16> (tone[i][c]);
    }

    inline Summary summarise (const Raster& a)
    {
        Summary out;
        for (int y = 0; y < Summary::down; ++y)
            for (int x = 0; x < Summary::across; ++x)
            {
                const auto* p = a.px.data() + (static_cast<std::size_t> (y * a.h / Summary::down) * static_cast<std::size_t> (a.w) + static_cast<std::size_t> (x * a.w / Summary::across)) * 4;
                const auto i = static_cast<std::size_t> (y * Summary::across + x);
                out.light[i] = static_cast<float> (0.3 * p[0] + 0.6 * p[1] + 0.1 * p[2]) / 255.0f;
                const auto linear = [] (int v) { return std::pow (static_cast<float> (v) / 255.0f, 2.2f); };
                out.colours[i] = { linear (p[0]), linear (p[1]), linear (p[2]) };
            }
        out.ready = true;
        return out;
    }

    // A luz que chega a cada canto da imagem, de volta ao linear.
    inline void addLight (Summary& out, const Photo::Light& light)
    {
        if (light.px.empty())
            return;
        for (int y = 0; y < Summary::down; ++y)
            for (int x = 0; x < Summary::across; ++x)
            {
                const auto* p = light.px.data() + (static_cast<std::size_t> ((2 * y + 1) * light.h / (2 * Summary::down)) * static_cast<std::size_t> (light.w) + static_cast<std::size_t> ((2 * x + 1) * light.w / (2 * Summary::across))) * 4;
                const auto linear = [] (int v) { return std::exp2 (static_cast<float> (v) / 512.0f - 10.0f); };
                out.arriving[static_cast<std::size_t> (y * Summary::across + x)] = { linear (p[0]), linear (p[1]), linear (p[2]) };
            }
        out.lit = true;
    }

    inline std::shared_ptr<const Photo> read (const juce::String& key, bool whole)
    {
        auto photo = std::make_shared<Photo>();
        Raster image, light;
        if (decode (key + "_jpg", image))
        {
            photo->levels.push_back (std::move (image));
            while (photo->levels.size() < 6 && photo->levels.back().h > 24)
                photo->levels.push_back (halved (photo->levels.back()));
            if (whole)
            {
                decode (key + "id_png", photo->id);
                Raster bare, loose;
                if (decode (key + "vazio_jpg", bare) && decode (key + "solto_png", loose))
                {
                    photo->bare.push_back (std::move (bare));
                    photo->loose.push_back (std::move (loose));
                    while (photo->bare.size() < photo->levels.size())
                        photo->bare.push_back (halved (photo->bare.back()));
                    for (int i = 0; i < 2; ++i)
                        photo->loose.push_back (halved (photo->loose.back()));
                }
                if (decode (key + "luz_jpg", light))
                    readLight (light, *photo);
            }
            photo->summary = summarise (photo->levels[juce::jmin (photo->levels.size() - 1, static_cast<std::size_t> (4))]);
            addLight (photo->summary, photo->light);
        }
        return photo;
    }

    // As duas últimas imagens abertas (uns 12 MB cada, o dobro com os soltos à parte) e o resumo de todas as que já passaram.
    struct Store
    {
        juce::CriticalSection loading, summaries;
        std::vector<std::pair<juce::String, std::shared_ptr<const Photo>>> recent;
        std::map<juce::String, Summary> known;
    };
    inline Store& store()
    {
        static Store s;
        return s;
    }
} // namespace detail

// Barato: só consulta o índice do que foi embutido.
inline bool has (const Arena& arena)
{
#if SALA_PHOTOS
    if (loader() == embedded)
    {
        int size = 0;
        return SalaPhotos::getNamedResource ((juce::String (arena.key) + "_jpg").toRawUTF8(), size) != nullptr && size > 0;
    }
#endif
    return loader() != embedded && loader() (juce::String (arena.key) + "_jpg").getSize() > 0;
}

// Pode levar dezenas de ms na primeira vez: chamar fora da thread da janela.
// keep = falso (miniaturas): só a imagem, sem tirar da memória os cenários em uso.
inline std::shared_ptr<const Photo> load (const Arena& arena, bool keep = true)
{
    auto& s = detail::store();
    const juce::String key (arena.key);
    const juce::ScopedLock lock (s.loading);
    for (std::size_t i = 0; i < s.recent.size(); ++i)
        if (s.recent[i].first == key)
        {
            std::rotate (s.recent.begin(), s.recent.begin() + static_cast<std::ptrdiff_t> (i), s.recent.begin() + static_cast<std::ptrdiff_t> (i) + 1);
            return s.recent.front().second;
        }
    auto photo = detail::read (key, keep);
    if (keep)
    {
        s.recent.insert (s.recent.begin(), { key, photo });
        if (s.recent.size() > 2)
            s.recent.pop_back();
    }
    const juce::ScopedLock lock2 (s.summaries);
    if (auto& known = s.known[key]; ! known.lit) // a miniatura não apaga o resumo completo
        known = photo->summary;
    return photo;
}

// Nunca espera pelos arquivos; antes de a imagem ser aberta, "ready" é falso.
inline Summary summary (const Arena& arena)
{
    auto& s = detail::store();
    const juce::ScopedLock lock (s.summaries);
    const auto it = s.known.find (arena.key);
    return it == s.known.end() ? Summary() : it->second;
}

//==============================================================================
// Quanto a sala atual foi esticada em relação à da imagem.
struct Fit
{
    Params from;             // sala da imagem
    Vec3 eye0, eye;          // câmera na sala da imagem e na atual
    double sideways = 1.0;   // tangente horizontal nova / original
    double upwards = 1.0;    // idem na vertical
    double edgeV = 0.66;     // tangente até onde a imagem vale, na vertical
};

inline Fit fitOf (const Arena& arena, const Params& p)
{
    Fit f;
    f.from = original (arena);
    f.eye0 = originalEye (f.from);
    const double sx = p.width / f.from.width, sy = p.length / f.from.length, sz = p.height / f.from.height;
    f.eye = { f.eye0.x * sx, f.eye0.y * sy, f.eye0.z * sz };
    f.sideways = sx / sy;
    f.upwards = sz / sy;
    return f;
}

//==============================================================================
// Medidas e posições para o desenho. A foto só pode ser esticada um pouco antes de os móveis
// parecerem de borracha; então a sala desenhada segue a de verdade de perto nas mudanças
// pequenas e vai cedendo nas grandes. Numa sala maior, quem toca e quem ouve também ficam menores,
// só não tanto quanto deveriam, para não sumirem. O som não passa por aqui.
constexpr double mostSkew = 0.32;   // oitavas entre largura e altura: até 1,25 para 1, com os móveis à parte
constexpr double leastSkew = 0.12;  // idem onde bancos e poltronas são parte do lugar: até 1,09 para 1
constexpr double mostCloser = 1.0;  // oitavas que a foto pode crescer...
constexpr double sizeShare = 0.6;   // quanto do tamanho geral aparece nas pessoas e nos instrumentos
constexpr double mostFarther = 0.5; // ...e encolher, até faltar imagem nas bordas

// Lugares com bancos, poltronas, estantes ou canteiros que fazem parte da foto: a sala muda mais de tamanho que de forma.
inline bool furnished (const Arena& arena)
{
    for (const char* key : { "chapel", "cathedral", "concerthall", "warehouse", "greenhouse" })
        if (juce::String (arena.key) == key)
            return true;
    return false;
}

inline double easing (double x, double most) { return most * std::tanh (x / most); }

// Quanto cada medida desenhada vale da medida real. Exato na sala da própria foto.
inline Params stagedSize (const Arena& arena, Params p)
{
    const auto& from = original (arena);
    const double w = std::log2 (p.width / from.width), l = std::log2 (p.length / from.length), h = std::log2 (p.height / from.height);
    const double skew = easing (h - w, furnished (arena) ? leastSkew : mostSkew), near = 0.5 * (w + h) - l, closer = easing (near, near > 0.0 ? mostCloser : mostFarther);
    const double sideways = closer - 0.5 * skew, upwards = closer + 0.5 * skew, length = (sizeShare * (w + l + h) - sideways - upwards) / 3.0;
    double W = from.width * std::exp2 (length + sideways), L = from.length * std::exp2 (length), H = from.height * std::exp2 (length + upwards);
    // Crescer por igual não muda a foto: traz tudo para a faixa que o modelo aceita.
    const double k = juce::jmin (1.0, 40.0 / W, juce::jmin (60.0 / L, 20.0 / H)), up = juce::jmax (1.0, 2.0 / (W * k), juce::jmax (2.0 / (L * k), 2.0 / (H * k)));
    p.width = static_cast<float> (W * k * up);
    p.length = static_cast<float> (L * k * up);
    p.height = static_cast<float> (H * k * up);
    return p;
}

// Teto alto: horizonte mais baixo na tela, para caber a altura.
inline double horizonOf (const Params& p) { return 0.46 + 0.10 * juce::jlimit (0.0, 1.0, (p.height - 4.0) / 12.0); }

// Sala mais comprida que a da imagem: aproxima a lente até quase caber na foto; o resto é continuação espelhada.
// Mais curta: abre um pouco a lente, para mostrar mais do lugar e ampliar menos a foto.
inline double lensOf (const Fit& fit, const Params& p, double w, double h)
{
    const double base = windowFocal * w, margin = 0.018 * w, horizon = horizonOf (p);
    const double needU = (0.5 * w + margin) / base / fit.sideways / edgeU, needV = (juce::jmax (horizon, 1.0 - horizon) * h + margin) / base / fit.upwards / fit.edgeV;
    const double need = juce::jmax (needU, needV);
    return need > 1.0 ? std::pow (need, 0.75) : juce::jlimit (0.72, 1.0, std::sqrt (need / 0.6));
}

// Quem está atrás ou ao lado da câmera entra em cena: o piso inteiro cabe na parte que se vê.
struct Stage
{
    double width, length, reach; // reach: metros à vista de cada lado, por metro à frente da câmera
    Vec3 eye;

    // hidden: largura da tela coberta pela gaveta.
    Stage (const Arena& arena, const Params& staged, double w, double h, double hidden) : width (staged.width), length (staged.length)
    {
        const auto fit = fitOf (arena, staged);
        eye = fit.eye;
        reach = juce::jmin (0.58, (0.5 * (w - hidden) - 0.06 * w) / (windowFocal * w * lensOf (fit, staged, w, h)));
    }

    // Longe o bastante da câmera para o objeto não descer atrás da barra de controles.
    double nearest() const { return eye.y - juce::jmin (0.42 * eye.y, juce::jmax (2.2, 3.4 * (eye.z - 0.8))); }

    // Igual até "knee"; dali até "top" comprime para caber em "most".
    static double squeeze (double v, double knee, double most, double top) { return top <= most || v <= knee ? v : knee + (v - knee) * (most - knee) / (top - knee); }
    static double release (double v, double knee, double most, double top) { return top <= most || v <= knee ? v : knee + (v - knee) * (top - knee) / (most - knee); }

    template <typename Map>
    double across (double x, double y, Map&& map) const
    {
        const double seen = reach * (eye.y - y), side = x < eye.x ? -1.0 : 1.0;
        return eye.x + side * map (std::abs (x - eye.x), 0.6 * seen, seen, side < 0.0 ? eye.x : width - eye.x);
    }

    Params place (Params p) const // frações reais -> frações desenhadas
    {
        const auto put = [this] (float& fx, float& fy) {
            const double most = nearest(), y = squeeze (fy * length, 0.6 * most, most, length), x = across (fx * width, y, squeeze);
            fx = static_cast<float> (x / width);
            fy = static_cast<float> (y / length);
        };
        put (p.sourceX, p.sourceY);
        put (p.listenerX, p.listenerY);
        for (auto& m : p.more)
            put (m.x, m.y);
        return p;
    }

    // Ponto do piso desenhado (metros) -> frações reais.
    juce::Point<double> fractions (double x, double y) const
    {
        const double most = nearest();
        y = juce::jlimit (0.0, most, y);
        return { juce::jlimit (0.0, 1.0, across (x, y, release) / width), juce::jlimit (0.0, 1.0, release (y, 0.6 * most, most, length) / length) };
    }
};

inline Params staged (const Arena& arena, const Params& p, double w, double h, double hidden)
{
    if (! has (arena) || w < 10.0)
        return p;
    const auto sized = stagedSize (arena, p);
    return Stage (arena, sized, w, h, hidden).place (sized);
}

// Desvio máximo do olhar: a imagem tem pouca sobra dos lados.
inline void limitLook (double& yaw, double& pitch)
{
    yaw = juce::jlimit (-0.14, 0.14, yaw);
    pitch = juce::jlimit (-0.05, 0.05, pitch);
}

// Ponto único para apontar a câmera. Sem imagem, é a câmera de sempre.
inline void aim (ArenaCamera& camera, const Arena& arena, const Params& p, juce::Rectangle<float> screen, double yaw = 0.0, double pitch = 0.0, double hidden = 0.0)
{
    if (! has (arena))
    {
        camera.set (p, screen, yaw, pitch, hidden);
        return;
    }
    const auto fit = fitOf (arena, p);
    limitLook (yaw, pitch);
    const double w = screen.getWidth(), h = screen.getHeight(), focal = windowFocal * w * lensOf (fit, p, w, h);
    camera.setPhoto (fit.eye, focal, screen.getCentreX() - 0.5 * hidden, screen.getY() + h * horizonOf (p), yaw, pitch);
}

//==============================================================================
namespace detail
{
    // Curva da foto: log2 do valor linear (1/512 de ponto) para 0..255. Medida no Blender.
    inline const std::vector<juce::uint8>& film()
    {
        static const auto table = [] {
            static const float curve[] { 0.0002f, 0.0008f, 0.0021f, 0.0045f, 0.0088f, 0.0158f, 0.0276f, 0.0463f, 0.0698f, 0.0987f, 0.1338f, 0.1761f, 0.2289f, 0.2928f, 0.3686f, 0.4566f,
                                         0.5459f, 0.6278f, 0.6990f, 0.7607f, 0.8138f, 0.8582f, 0.8965f, 0.9293f, 0.9571f, 0.9812f, 1.0f, 1.0f }; // de -10 em diante, a cada meio ponto
            std::vector<juce::uint8> out (11264);
            for (std::size_t i = 0; i < out.size(); ++i)
            {
                const float at = juce::jlimit (0.0f, 25.999f, (static_cast<float> (i) / 512.0f - 18.0f + 10.0f) * 2.0f);
                const auto k = static_cast<std::size_t> (at);
                out[i] = static_cast<juce::uint8> ((curve[k] + (curve[k + 1] - curve[k]) * (at - static_cast<float> (k))) * 255.0f + 0.5f);
            }
            return out;
        }();
        return table;
    }

    inline float fastLog2 (float x)
    {
        std::uint32_t bits = 0;
        std::memcpy (&bits, &x, sizeof (bits));
        return static_cast<float> (static_cast<int> (bits >> 23) - 127) + static_cast<float> (bits & 0x7fffffu) / 8388608.0f;
    }

    // Quatro canais de 8 bits em lugares de 16, para somar todos de uma vez.
    inline std::uint64_t spread (const juce::uint8* p)
    {
        std::uint32_t v = 0;
        std::memcpy (&v, p, sizeof (v));
        const std::uint64_t a = (v | (static_cast<std::uint64_t> (v) << 16)) & 0x0000ffff0000ffffull;
        return (a | (a << 8)) & 0x00ff00ff00ff00ffull;
    }
    inline int lane (std::uint64_t v, int c)
    {
#if JUCE_LITTLE_ENDIAN
        return static_cast<int> ((v >> (16 * c)) & 0xffffu);
#else
        return static_cast<int> ((v >> (16 * (3 - c))) & 0xffffu);
#endif
    }

    // Amostra bilinear; x e y em 1/256 de pixel, presos à imagem.
    inline void sample (const Raster& a, int x, int y, int* out)
    {
        x = juce::jlimit (0, (a.w - 1) * 256 - 1, x);
        y = juce::jlimit (0, (a.h - 1) * 256 - 1, y);
        const auto fx = static_cast<std::uint64_t> (x & 255), fy = static_cast<std::uint64_t> (y & 255);
        const auto* p = a.px.data() + (static_cast<std::ptrdiff_t> (y >> 8) * a.w + (x >> 8)) * 4;
        const auto* q = p + a.w * 4;
        constexpr std::uint64_t keep = 0x00ff00ff00ff00ffull;
        const auto top = ((spread (p) * (256 - fx) + spread (p + 4) * fx) >> 8) & keep, low = ((spread (q) * (256 - fx) + spread (q + 4) * fx) >> 8) & keep;
        const auto all = ((top * (256 - fy) + low * fy) >> 8) & keep;
        for (int c = 0; c < 3; ++c)
            out[c] = lane (all, c);
    }
    inline void sample (const Photo::Light& a, float u, float v, int* out)
    {
        const int x = juce::jlimit (0, (a.w - 1) * 256 - 1, static_cast<int> (((0.5f + 0.5f * u) * static_cast<float> (a.w) - 0.5f) * 256.0f));
        const int y = juce::jlimit (0, (a.h - 1) * 256 - 1, static_cast<int> ((0.5f * static_cast<float> (a.h) - 0.5f * v * static_cast<float> (a.w) - 0.5f) * 256.0f));
        const int fx = x & 255, fy = y & 255;
        const auto* p = a.px.data() + (static_cast<std::ptrdiff_t> (y >> 8) * a.w + (x >> 8)) * 4;
        const auto* q = p + a.w * 4;
        for (int c = 0; c < 3; ++c)
        {
            const int up = p[c] * 256 + (p[c + 4] - p[c]) * fx, down = q[c] * 256 + (q[c + 4] - q[c]) * fx;
            out[c] = (up + (((down - up) >> 8) * fy)) >> 8;
        }
    }

    enum Surface { wallFace = 0, floorFace, ceilingFace };

    // Um fundo em andamento: tudo que não muda de um pixel para o outro.
    struct Painter
    {
        const juce::String key;
        const Photo& photo;
        const Fit& fit;
        Params p;
        bool fine;

        const Raster* view = nullptr;              // nível da imagem com a resolução certa
        std::array<const Texture*, 3> material {}; // só nas superfícies trocadas
        const std::vector<Raster>* room = nullptr; // a foto inteira ou, com os soltos à parte, a sala vazia
        struct Piece                               // um grupo de soltos no lugar novo
        {
            int code;
            float u0, v0, u1, v1, size;            // onde pisa na foto e agora; tamanho
            float left, right, low, high;          // caixa atual
        };
        std::vector<Piece> pieces;
        const Raster* front = nullptr;             // nível da foto e da máscara para os soltos
        const Raster* mask = nullptr;
        std::vector<juce::uint8> cover;            // quanto de cada pixel do id é superfície trocada
        bool repaints = false;

        // Sala atual em torno do olho, em metros.
        float left = 1, right = 1, up = 1, down = 1, deep = 1;
        float ku = 1, kv = 1, limitV = 0.66f, focal = 1; // focal em pixels do fundo

        Painter (const juce::String& arenaKey, const Photo& ph, const Fit& f, const Params& params, float focalPixels, bool best)
            : key (arenaKey), photo (ph), fit (f), p (params), fine (best), focal (focalPixels)
        {
            const auto metres = [] (double v) { return static_cast<float> (v); };
            left = metres (fit.eye.x);
            right = metres (p.width - fit.eye.x);
            down = metres (fit.eye.z);
            up = metres (p.height - fit.eye.z);
            deep = metres (fit.eye.y);
            ku = metres (1.0 / fit.sideways);
            kv = metres (1.0 / fit.upwards);
            const auto& full = photo.levels.front();
            limitV = juce::jmin (metres (fit.edgeV), static_cast<float> (full.h) / static_cast<float> (full.w) * 0.992f);

            // Redução da imagem: média geométrica dos dois eixos, para não serrilhar nem borrar demais.
            const float shrink = 0.5f * static_cast<float> (full.w) / focal * std::sqrt (ku * kv);
            const int level = juce::jlimit (0, static_cast<int> (photo.levels.size()) - 1, static_cast<int> (std::floor (std::log2 (juce::jmax (0.01f, shrink)) + 0.35f)));
            room = &photo.levels;
            separate();
            view = &(*room)[static_cast<std::size_t> (level)];

            if (! photo.canRepaint())
                return;
            const std::array<int, 3> wanted { p.walls, p.floor, p.ceiling };
            const std::array<bool, 3> changed { p.walls != fit.from.walls, p.floor != fit.from.floor, p.ceiling != fit.from.ceiling };
            for (std::size_t s = 0; s < 3; ++s)
                if (changed[s])
                {
                    material[s] = &texture (wanted[s]);
                    repaints = true;
                }
            if (! repaints)
                return;
            cover.resize (photo.id.px.size() / 4);
            for (std::size_t i = 0; i < cover.size(); ++i)
            {
                int sum = 0;
                for (std::size_t s = 0; s < 3; ++s)
                    if (changed[s])
                        sum += photo.id.px[i * 4 + s];
                cover[i] = static_cast<juce::uint8> (juce::jmin (255, sum));
            }
        }

        // Na sala da própria foto não há o que separar.
        void separate()
        {
            const bool changed = p.walls != fit.from.walls || p.floor != fit.from.floor || p.ceiling != fit.from.ceiling;
            const bool moved = std::abs (fit.sideways - 1.0) > 0.001 || std::abs (fit.upwards - 1.0) > 0.001 || std::abs (p.length / fit.from.length - 1.0f) > 0.001f;
            if (photo.loose.empty() || ! (changed || moved))
                return;
            room = &photo.bare;
            // Do tamanho de verdade: longe fica menor. Numa sala estreita cede um pouco, para caber.
            const double fits = 1.12 * std::sqrt (fit.sideways * fit.upwards), size = juce::jmin (static_cast<double> (fit.from.length / p.length), fits);
            const int smaller = juce::jlimit (0, static_cast<int> (photo.levels.size()) - 1, static_cast<int> (std::floor (std::log2 (juce::jmax (0.01, 0.5 * photo.levels.front().w / (focal * size))) + 0.35)));
            front = &photo.levels[static_cast<std::size_t> (smaller)];
            mask = &photo.loose[static_cast<std::size_t> (juce::jmin (smaller, static_cast<int> (photo.loose.size()) - 1))];
            for (const auto& l : looseInfos)
            {
                if (juce::String (l.key) != key)
                    continue;
                const double depth = juce::jmax (0.2, fit.eye0.y - l.y), u = (l.x - fit.eye0.x) / depth, v = -fit.eye0.z / depth;
                Piece q { l.group * 20, static_cast<float> (u), static_cast<float> (v), static_cast<float> (u * (l.free && fit.sideways > 1.0 ? std::pow (fit.sideways, 0.35) : fit.sideways)), static_cast<float> (v * fit.upwards), static_cast<float> (size), 0, 0, 0, 0 };
                // O que a borda da foto cortou continua espelhado, como o resto da sala.
                const float more = 0.3f;
                q.left = q.u1 + (l.left - (l.left < -0.99f ? more : 0.0f) - q.u0) * q.size;
                q.right = q.u1 + (l.right + (l.right > 0.99f ? more : 0.0f) - q.u0) * q.size;
                q.low = q.v1 + (l.low - (l.low < -0.66f ? more : 0.0f) - q.v0) * q.size;
                q.high = q.v1 + (l.high - q.v0) * q.size;
                pieces.push_back (q);
            }
        }

        // Os soltos sobre a sala vazia, do fundo para a frente.
        void addPieces (float u, float v, int* rgb) const
        {
            const auto& full = photo.loose.front();
            for (const auto& q : pieces)
            {
                if (u < q.left || u > q.right || v < q.low || v > q.high)
                    continue;
                constexpr float edge = 0.998f;
                const float bottom = -limitV * 1.004f;
                float pu = q.u0 + (u - q.u1) / q.size, pv = q.v0 + (v - q.v1) / q.size;
                pu = pu > edge ? 2.0f * edge - pu : (pu < -edge ? -2.0f * edge - pu : pu);
                pv = pv < bottom ? 2.0f * bottom - pv : pv;
                const int nx = juce::jlimit (0, full.w - 1, (across (pu, full.w) + 128) >> 8), ny = juce::jlimit (0, full.h - 1, (downTo (pv, full.w, full.h) + 128) >> 8);
                if (full.px[(static_cast<std::size_t> (ny) * static_cast<std::size_t> (full.w) + static_cast<std::size_t> (nx)) * 4 + 1] != q.code)
                    continue;
                int m[4];
                sample (*mask, across (pu, mask->w), downTo (pv, mask->w, mask->h), m);
                for (int c = 0; c < 3; ++c)
                    rgb[c] = juce::jmin (255, (rgb[c] * m[2] + 64) >> 7);
                if (m[0] < 2)
                    continue;
                int seen[4];
                sample (*front, across (pu, front->w), downTo (pv, front->w, front->h), seen);
                for (int c = 0; c < 3; ++c)
                    rgb[c] += ((seen[c] - rgb[c]) * (m[0] + (m[0] >> 7))) >> 8;
            }
        }

        // Tangentes na foto. O que passa da borda está perto demais da câmera para ter saído na imagem:
        // repete, como num espelho, o que a mesma superfície mostra mais à frente.
        void intoPhoto (float& u, float& v) const
        {
            const float over = juce::jmax (std::abs (u) / edgeU, std::abs (v) / limitV);
            if (over > 1.0f)
            {
                const float k = 1.0f / (2.0f * over - 1.0f);
                u *= k;
                v *= k;
            }
        }

        static int across (float u, int w) { return static_cast<int> (((0.5f + 0.5f * u) * static_cast<float> (w) - 0.5f) * 256.0f); }
        static int downTo (float v, int w, int h) { return static_cast<int> ((0.5f * static_cast<float> (h) - 0.5f * v * static_cast<float> (w) - 0.5f) * 256.0f); }

        struct Hit
        {
            float depth;
            Surface surface;
            bool front;
        };
        Hit trace (float u, float v) const
        {
            Hit h { deep, wallFace, true };
            const float side = u > 0.0f ? right / juce::jmax (1.0e-5f, u) : left / juce::jmax (1.0e-5f, -u);
            if (side < h.depth)
                h = { side, wallFace, false };
            const float plane = v > 0.0f ? up / juce::jmax (1.0e-5f, v) : down / juce::jmax (1.0e-5f, -v);
            if (plane < h.depth)
                h = { plane, v > 0.0f ? ceilingFace : floorFace, false };
            return h;
        }

        // Cor de um ponto de superfície trocada, já na curva da foto.
        void shade (float u, float v, const Hit& hit, float u0, float v0, int x, int y, int* rgb) const
        {
            const auto& t = *material[static_cast<std::size_t> (hit.surface)];
            const float z = hit.depth, footprint = z / focal; // metros por pixel, de frente
            float a, b, da = footprint, db = footprint;
            if (hit.surface == wallFace)
            {
                a = hit.front ? u * z + left : z;
                b = v * z + down;
                if (! hit.front)
                    da = juce::jmax (footprint, footprint * z / (u > 0.0f ? right : left));
            }
            else
            {
                a = u * z + left;
                b = z;
                db = juce::jmax (footprint, footprint * z / (v > 0.0f ? up : down));
            }
            const float su = static_cast<float> (t.levels.front().size) / t.across, sv = static_cast<float> (t.levels.front().size) / t.along;
            a *= su;
            b *= sv;
            da *= su;
            db *= sv;
            const bool alongB = db > da;
            const float major = juce::jmax (da, db), minor = juce::jmax (0.7f, juce::jmin (da, db));
            const int taps = juce::jlimit (1, fine ? 8 : 2, static_cast<int> (major / minor + 0.5f));
            static constexpr float dither[16] { 0.03f, 0.53f, 0.16f, 0.66f, 0.78f, 0.28f, 0.91f, 0.41f, 0.22f, 0.72f, 0.09f, 0.59f, 0.97f, 0.47f, 0.84f, 0.34f };
            const float blurred = juce::jmax (minor, major / static_cast<float> (taps) * 0.8f);
            const int level = juce::jlimit (0, static_cast<int> (t.levels.size()) - 1, static_cast<int> (fastLog2 (blurred) + dither[(y & 3) * 4 + (x & 3)] + 0.85f) - 1);
            const auto& l = t.levels[static_cast<std::size_t> (level)];
            const float k = 256.0f / static_cast<float> (1 << level);
            const int mask = l.size * 256 - 1;
            std::uint64_t total = 0;
            constexpr std::uint64_t keep = 0x0fff0fff0fff0fffull;
            for (int i = 0; i < taps; ++i)
            {
                const float off = ((static_cast<float> (i) + 0.5f) / static_cast<float> (taps) - 0.5f) * major;
                const int tx = (static_cast<int> ((alongB ? a : a + off) * k) - 128) & mask, ty = (static_cast<int> ((alongB ? b + off : b) * k) - 128) & mask;
                const int x0 = tx >> 8, x1 = (x0 + 1) & (l.size - 1), y0 = (ty >> 8) * l.size, y1 = (y0 + l.size) & (l.size * l.size - 1);
                const auto fx = static_cast<std::uint64_t> ((tx & 255) >> 4), fy = static_cast<std::uint64_t> ((ty & 255) >> 4);
                const auto* px = l.px.data();
                const auto top = spread (px + (y0 + x0) * 4) * (16 - fx) + spread (px + (y0 + x1) * 4) * fx, low = spread (px + (y1 + x0) * 4) * (16 - fx) + spread (px + (y1 + x1) * 4) * fx;
                total += ((top * (16 - fy) + low * fy) >> 4) & keep; // 1/16 de passo
            }
            const float share = 1.0f / static_cast<float> (taps);
            const auto tex = [&] (int c) { return static_cast<int> (static_cast<float> (lane (total, c)) * share); };

            int light[4];
            sample (photo.light, u0, v0, light);
            const auto& curve = film();
            for (int c = 0; c < 3; ++c)
                rgb[c] = curve[static_cast<std::size_t> (juce::jlimit (0, 11263, tex (c) + light[c]))];

            // Brilho: a própria foto, espelhada no plano da superfície.
            const int gloss = tex (3) >> 4;
            if (gloss < 6)
                return;
            float ru = u, rv = v, facing = 1.0f;
            int rough = t.roughness;
            if (hit.surface != wallFace)
            {
                const float gap = v > 0.0f ? up : down, s = v > 0.0f ? 1.0f : -1.0f;
                const float d = juce::jmin (deep, (u > 0.0f ? right : left) / juce::jmax (1.0e-4f, std::abs (u)), (gap + up + down) / juce::jmax (1.0e-4f, std::abs (v)));
                rv = -v + s * 2.0f * gap / d;
                facing = std::abs (v);
            }
            else if (! hit.front)
            {
                const float gap = u > 0.0f ? right : left, s = u > 0.0f ? 1.0f : -1.0f;
                const float d = juce::jmin (deep, (gap + left + right) / juce::jmax (1.0e-4f, std::abs (u)), (v > 0.0f ? up : down) / juce::jmax (1.0e-4f, std::abs (v)));
                ru = -u + s * 2.0f * gap / d;
                facing = std::abs (u);
            }
            else // de frente: o que está atrás da câmera não existe na foto; um vulto do próprio lugar serve
            {
                ru = -0.8f * u;
                rough = 4;
            }
            const float cosine = facing / std::sqrt (1.0f + u * u + v * v), grazing = (1.0f - cosine) * (1.0f - cosine);
            const float amount = static_cast<float> (gloss) / 255.0f * (0.16f + 0.84f * grazing * grazing);
            const auto& mirror = (*room)[static_cast<std::size_t> (juce::jmin (rough, static_cast<int> (room->size()) - 1))];
            int seen[4];
            ru *= ku;
            rv *= kv;
            intoPhoto (ru, rv);
            sample (mirror, across (ru, mirror.w), downTo (rv, mirror.w, mirror.h), seen);
            for (int c = 0; c < 3; ++c)
                rgb[c] += static_cast<int> (static_cast<float> (seen[c] * (255 - rgb[c]) / 255) * amount);
        }

        // u, v: direção; x, y: pixel do fundo.
        void pixel (float u, float v, int x, int y, int* rgb) const
        {
            surface (u, v, x, y, rgb);
            if (! pieces.empty())
                addPieces (u, v, rgb);
        }
        void surface (float u, float v, int x, int y, int* rgb) const
        {
            float u0 = u * ku, v0 = v * kv;
            intoPhoto (u0, v0);
            sample (*view, across (u0, view->w), downTo (v0, view->w, view->h), rgb);
            if (! repaints)
                return;

            const int w = photo.id.w, ix = juce::jlimit (0, (w - 1) * 256 - 1, across (u0, w)), iy = juce::jlimit (0, (photo.id.h - 1) * 256 - 1, downTo (v0, w, photo.id.h));
            const auto first = static_cast<std::ptrdiff_t> (iy >> 8) * w + (ix >> 8);
            const auto* m = cover.data() + first;
            const int fx = ix & 255, fy = iy & 255;
            const int amount = ((m[0] * (256 - fx) + m[1] * fx) * (256 - fy) + (m[w] * (256 - fx) + m[w + 1] * fx) * fy) >> 16;
            if (amount <= 2)
                return;
            auto hit = trace (u, v);
            if (material[static_cast<std::size_t> (hit.surface)] == nullptr)
            {
                // Relevo que passa da quina: vale a superfície que o id aponta.
                const auto* q = photo.id.px.data() + first * 4;
                int most = 0;
                for (int s = 0; s < 3; ++s)
                    if (material[static_cast<std::size_t> (s)] != nullptr && q[s] > most)
                    {
                        hit.surface = static_cast<Surface> (s);
                        most = q[s];
                    }
                if (most == 0)
                    return;
            }
            int fresh[4];
            shade (u, v, hit, u0, v0, x, y, fresh);
            for (int c = 0; c < 3; ++c)
                rgb[c] += ((fresh[c] - rgb[c]) * (amount + (amount >> 7))) >> 8;
        }
    };
} // namespace detail

// Pinta a imagem inteira. O pixel (i, j) mostra o ponto lógico ((i, j) + 0.5) / pixels + origin.
// fine = falso: rascunho para o arraste. Devolve falso se o cenário não tem imagem.
// Miniaturas (keep = falso) saem com os materiais da própria imagem.
inline bool paint (juce::Image& out, const Arena& arena, const Params& p, const ArenaCamera& camera, juce::Point<float> origin, double pixels, bool fine = true, bool keep = true)
{
    const auto photo = load (arena, keep);
    if (! photo->isValid())
        return false;
    const auto fit = fitOf (arena, p);
    const detail::Painter painter (arena.key, *photo, fit, p, static_cast<float> (camera.focal * pixels), fine);
    juce::Image::BitmapData dst (out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < dst.height; ++y)
    {
        // Direção de cada pixel nos eixos da sala.
        const auto ray = camera.rayRow (origin.x + 0.5 / pixels, 1.0 / pixels, origin.y + (y + 0.5) / pixels);
        auto* to = dst.getLinePointer (y);
        for (int x = 0; x < dst.width; ++x, to += dst.pixelStride)
        {
            const float at = static_cast<float> (x), k = 1.0f / (ray.deep + ray.deepStep * at);
            int rgb[4];
            painter.pixel ((ray.side + ray.sideStep * at) * k, (ray.up + ray.upStep * at) * k, x, y, rgb);
            to[juce::PixelRGB::indexR] = static_cast<juce::uint8> (juce::jlimit (0, 255, rgb[0]));
            to[juce::PixelRGB::indexG] = static_cast<juce::uint8> (juce::jlimit (0, 255, rgb[1]));
            to[juce::PixelRGB::indexB] = static_cast<juce::uint8> (juce::jlimit (0, 255, rgb[2]));
        }
    }
    return true;
}

//==============================================================================
// Vida da cena: poeira que só aparece onde a foto tem luz e brilha um pouco com a cauda.
inline void paintLive (juce::Graphics& g, const ArenaView& view, const Arena& arena)
{
    const auto known = summary (arena);
    if (! known.ready)
        return;
    const auto fit = fitOf (arena, view.p);
    const auto t = static_cast<float> (view.time);
    for (int i = 0; i < 46; ++i)
    {
        const auto r = [i] (int k) { return detail::hash (i, k, 91); };
        // Deriva lenta, a poucos metros da câmera.
        const float x = std::fmod (r (0) + 0.0035f * t * (r (3) - 0.4f) + 0.012f * std::sin (t * 0.21f + 6.0f * r (4)) + 400.0f, 1.0f);
        const float z = std::fmod (r (1) + 0.0022f * t * (r (5) - 0.55f) + 0.010f * std::sin (t * 0.17f + 6.0f * r (6)) + 400.0f, 1.0f);
        const double depth = juce::jmin (1.0 + 5.0 * r (2), 0.8 * fit.eye.y);
        const Vec3 at { x * view.p.width, fit.eye.y - depth, (0.15 + 0.8 * z) * view.p.height };
        if (! view.inFront (at))
            continue;
        const double u = (at.x - fit.eye.x) / depth / fit.sideways, v = (at.z - fit.eye.z) / depth / fit.upwards;
        const int cx = juce::jlimit (0, Summary::across - 1, static_cast<int> ((0.5 + 0.5 * u) * Summary::across)), cy = juce::jlimit (0, Summary::down - 1, static_cast<int> ((0.5 - 0.75 * v) * Summary::down));
        const float lit = smooth (0.12f, 0.7f, known.light[static_cast<std::size_t> (cy * Summary::across + cx)]);
        const float twinkle = 0.6f + 0.4f * std::sin (t * (0.5f + r (7)) + 6.0f * r (8));
        const float edge = juce::jmin (1.0f, 8.0f * juce::jmin (x, 1.0f - x, juce::jmin (z, 1.0f - z)));
        const float a = juce::jmin (0.5f, lit * twinkle * edge * (0.20f + 0.30f * view.tail + 0.15f * view.hit));
        if (a < 0.012f)
            continue;
        const auto q = view.project (at);
        const float size = juce::jlimit (0.6f, 2.0f, 0.0011f * view.pixelsPerMetre (at) * (0.6f + r (9)));
        const auto dust = juce::Colour (0xfffff2dc);
        g.setColour (dust.withAlpha (a * 0.3f));
        g.fillEllipse (q.x - size * 2.0f, q.y - size * 2.0f, size * 4.0f, size * 4.0f);
        g.setColour (dust.withAlpha (a));
        g.fillEllipse (q.x - size, q.y - size, size * 2.0f, size * 2.0f);
    }
}
} // namespace sala::photo
