#pragma once

// Pinta os fundos fora da thread da janela: um cenário pode levar algumas centenas de ms.
// Uma thread só, dividida entre as janelas abertas; as miniaturas vão uma a uma, entre os fundos.

#include "ObjectSprite.h"
#include "SceneLight.h"

#include <atomic>
#include <map>
#include <memory>

namespace sala
{
// Pedido de um fundo. Nada aqui aponta para a janela: ela pode fechar antes de ele ficar pronto.
struct BackgroundJob
{
    const Arena* arena = nullptr;
    Params p, actual; // desenhada e real
    ArenaCamera camera;
    juce::Rectangle<float> screen;
    float overscan = 0.0f;
    double scale = 1.0, quality = 1.0;

    juce::Image result;
    double cost = 0.0; // ms
    std::atomic<bool> done { false };

    void run()
    {
        const double start = juce::Time::getMillisecondCounterHiRes();
        const auto area = screen.expanded (overscan);
        const auto size = [&] (float length, double k) { return static_cast<int> (std::ceil (length * scale * k)) + 2; };
        auto image = light::makeImage (size (area.getWidth(), quality), size (area.getHeight(), quality));
        const bool pictured = photo::paint (image, *arena, p, camera, area.getPosition(), scale * quality, quality >= 1.0);
        {
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::translation (overscan, overscan).scaled (static_cast<float> (scale * quality)));
            if (! pictured) // imagem que falta ou não abre: um escuro neutro, e o resto da cena por cima
                g.fillAll (juce::Colour (0xff1a1a1c));
            shade (g, area);
        }
        if (quality < 1.0) // rascunho: amplia para o tamanho certo
        {
            result = light::makeImage (size (area.getWidth(), 1.0), size (area.getHeight(), 1.0));
            juce::Graphics g (result);
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.drawImage (image, result.getBounds().toFloat());
        }
        else
        {
            result = image;
        }
        cost = juce::Time::getMillisecondCounterHiRes() - start;
        done.store (true, std::memory_order_release);
    }

private:
    // Penumbra: segura as letras de cima, os controles de baixo e os cantos.
    void shade (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        const auto band = [&] (float y0, float y1, float a0, float a1) {
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (a0), 0.0f, y0, juce::Colours::black.withAlpha (a1), 0.0f, y1, false));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (area.getX(), y0, area.getRight(), y1));
        };
        const float W = screen.getWidth(), H = screen.getHeight();
        band (area.getY(), H * 0.22f, 0.30f, 0.0f);
        band (H * 0.76f, area.getBottom(), 0.0f, 0.38f);
        juce::ColourGradient corners (juce::Colours::transparentBlack, W * 0.5f, H * 0.45f, juce::Colours::black.withAlpha (0.24f), area.getX(), area.getY(), true);
        corners.addColour (0.6, juce::Colours::transparentBlack);
        g.setGradientFill (corners);
        g.fillRect (area);

        // Véu atrás do nome do lugar, para as letras lerem também sobre janelas claras.
        juce::ColourGradient veil (juce::Colours::black.withAlpha (0.50f), 0.0f, 0.0f, juce::Colours::transparentBlack, 1.0f, 0.0f, true);
        veil.addColour (0.45, juce::Colours::black.withAlpha (0.36f));
        juce::Graphics::ScopedSaveState saved (g);
        g.addTransform (juce::AffineTransform::scale (560.0f, 170.0f).translated (260.0f, 146.0f));
        g.setGradientFill (veil);
        g.fillEllipse (-1.0f, -1.0f, 2.0f, 2.0f);
    }
};

class ArenaPainter
{
public:
    static constexpr int thumbW = 248, thumbH = 140;

    ~ArenaPainter() { pool.removeAllJobs (true, 20000); } // espera a pintura em andamento, sem cortar a thread

    void submit (std::shared_ptr<BackgroundJob> job)
    {
        pool.addJob ([job] { job->run(); });
    }

    // Pede a miniatura se ainda não foi pedida; inválida enquanto não estiver pronta.
    juce::Image thumbnail (const Arena& arena) const
    {
        const juce::ScopedLock lock (guard);
        const auto it = images.find (arena.key);
        return it == images.end() ? juce::Image() : it->second;
    }
    bool isBusy() const { return pool.getNumJobs() > 0; }

    void requestThumbnail (const Arena& arena, const Params& p)
    {
        pool.addJob ([this, a = &arena, p] {
            auto image = light::makeImage (thumbW, thumbH);
            const juce::Rectangle<float> screen (0.0f, 0.0f, static_cast<float> (thumbW), static_cast<float> (thumbH));
            ArenaCamera camera;
            photo::aim (camera, *a, p, screen);
            photo::paint (image, *a, p, camera, {}, 1.0, true, false);
            const juce::ScopedLock lock (guard);
            images[a->key] = image;
        });
    }

    // Objeto pronto para uso, ou nulo enquanto abre. Fica na memória só enquanto alguém o segura.
    std::shared_ptr<const sprite::Sheet> object (const char* key)
    {
        const juce::ScopedLock lock (guard);
        auto& entry = objects[key];
        if (auto ready = entry.sheet.lock())
        {
            entry.fresh = nullptr;
            return ready;
        }
        if (! entry.asked)
        {
            entry.asked = true;
            pool.addJob ([this, key] {
                auto sheet = sprite::load (key);
                const juce::ScopedLock inner (guard);
                auto& to = objects[key];
                to.sheet = sheet;
                to.fresh = sheet;             // até a janela pegar
                to.asked = sheet == nullptr;  // não abre: não insiste
            });
        }
        return nullptr;
    }

    // Miniatura de um objeto, para a lista de fontes.
    void requestObjectThumbnail (const char* key)
    {
        pool.addJob ([this, key] {
            {
                const juce::ScopedLock lock (guard);
                if (images.count (objectImage (key)) != 0)
                    return;
            }
            const auto sheet = sprite::load (key);
            if (sheet == nullptr)
                return;
            // Microfone: só a cabeça, que é o que os distingue; o pedestal é igual em todos.
            const auto& info = *sheet->info;
            const bool mic = sprite::isRound (info);
            const int frame = mic ? 1 : juce::jmin (info.frames / 2 + 1, info.frames - 1);
            sprite::Lighting light;
            light.ambient = { 0.75f, 0.75f, 0.75f };
            light.left = { 1.0f, 0.96f, 0.9f };
            light.shadow = 0.0f;
            const auto whole = sprite::develop (*sheet, frame, mic ? 0u : 1u, 0.0f, light);
            auto box = sheet->body[static_cast<std::size_t> (frame)];
            if (mic)
            {
                const float side = info.perMetre * (juce::String (key) == "disc" || juce::String (key) == "pair" ? 0.36f : 0.27f);
                box = juce::Rectangle<float> (info.anchorX - 0.5f * side, box.getY() - 5.0f, side, side);
            }
            const auto body = (mic ? box : box * 0.5f).getSmallestIntegerContainer().getIntersection (whole.getBounds());
            const auto image = whole.getClippedImage (body).createCopy();
            const juce::ScopedLock lock (guard);
            images[objectImage (key)] = image;
        });
    }
    juce::Image objectThumbnail (const char* key) const
    {
        const juce::ScopedLock lock (guard);
        const auto it = images.find (objectImage (key));
        return it == images.end() ? juce::Image() : it->second;
    }

private:
    struct Object
    {
        std::weak_ptr<const sprite::Sheet> sheet;
        std::shared_ptr<const sprite::Sheet> fresh;
        bool asked = false;
    };
    static juce::String objectImage (const char* key) { return "objeto " + juce::String (key); }

    juce::CriticalSection guard;
    std::map<juce::String, juce::Image> images;
    std::map<juce::String, Object> objects;
    juce::ThreadPool pool { 1 }; // por último: termina os pedidos antes de o resto sumir
};
} // namespace sala
