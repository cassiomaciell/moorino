// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "messages/Emote.hpp"
#include "messages/Image.hpp"
#include "messages/layouts/MessageLayoutContainer.hpp"
#include "messages/layouts/MessageLayoutContext.hpp"
#include "messages/layouts/MessageLayoutElement.hpp"
#include "messages/Message.hpp"
#include "messages/MessageBuilder.hpp"
#include "messages/MessageElement.hpp"
#include "mocks/BaseApplication.hpp"
#include "providers/bttv/BttvEmotes.hpp"
#include "providers/ffz/FfzEmotes.hpp"
#include "singletons/Fonts.hpp"
#include "singletons/Settings.hpp"
#include "singletons/Theme.hpp"
#include "Test.hpp"

#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPixmap>

using namespace chatterino;

namespace {

class EmoteEffectsMockApp : public mock::BaseApplication
{
public:
    EmoteEffectsMockApp()
        : theme(this->paths_)
        , fonts(this->settings)
    {
    }

    Theme *getThemes() override
    {
        return &this->theme;
    }

    Fonts *getFonts() override
    {
        return &this->fonts;
    }

    Theme theme;
    Fonts fonts;
};

EmotePtr makePixmapEmote(const QString &name, const QPixmap &pixmap,
                         bool zeroWidth = false, EmoteEffectFlags effects = {})
{
    auto img = Image::fromResourcePixmap(pixmap, 1.0);
    return std::make_shared<const Emote>(Emote{
        .name = EmoteName{name},
        .images = ImageSet{img, Image::getEmpty(), Image::getEmpty()},
        .tooltip = Tooltip{name},
        .homePage = Url{},
        .zeroWidth = zeroWidth,
        .effects = effects,
    });
}

QPixmap makeAsymmetricPixmap(QColor leftColor, QColor rightColor, int width = 2,
                             int height = 2)
{
    QImage img(width, height, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            img.setPixelColor(x, y, x < width / 2 ? leftColor : rightColor);
        }
    }
    return QPixmap::fromImage(img);
}

QPixmap makeSolidPixmap(QColor color, int width, int height)
{
    QImage img(width, height, QImage::Format_ARGB32_Premultiplied);
    img.fill(color);
    return QPixmap::fromImage(img);
}

MessageLayoutElement *findFirstElement(const MessageLayoutContainer &container)
{
    const int maxY = static_cast<int>(container.getHeight()) + 1;
    for (int y = 0; y <= maxY; ++y)
    {
        for (int x = 0; x < 40; ++x)
        {
            if (auto *elem = container.getElementAt(QPointF(x, y)))
            {
                return elem;
            }
        }
    }
    return nullptr;
}

}  // namespace

TEST(EmoteEffects, ParseFfzGlobalEmotes)
{
    EmoteEffectsMockApp app;

    const auto jsonDoc = QJsonDocument::fromJson(R"({
        "default_sets": [3, 1539687],
        "sets": {
            "3": {
                "id": 3,
                "emoticons": [
                    {
                        "id": 25927,
                        "name": "CatBag",
                        "width": 28,
                        "height": 28,
                        "modifier": false,
                        "modifier_flags": 0,
                        "owner": { "display_name": "FFZ" },
                        "urls": { "1": "https://cdn.frankerfacez.com/emote/25927/1" }
                    }
                ]
            },
            "1539687": {
                "id": 1539687,
                "emoticons": [
                    {
                        "id": 720508,
                        "name": "ffzX",
                        "width": 32,
                        "height": 32,
                        "modifier": true,
                        "modifier_flags": 3,
                        "owner": { "display_name": "SirStendec" },
                        "urls": { "1": "https://cdn.frankerfacez.com/emote/720508/1" }
                    },
                    {
                        "id": 720509,
                        "name": "ffzY",
                        "width": 32,
                        "height": 32,
                        "modifier": true,
                        "modifier_flags": 5,
                        "owner": { "display_name": "SirStendec" },
                        "urls": { "1": "https://cdn.frankerfacez.com/emote/720509/1" }
                    },
                    {
                        "id": 720507,
                        "name": "ffzW",
                        "width": 32,
                        "height": 32,
                        "modifier": true,
                        "modifier_flags": 9,
                        "owner": { "display_name": "SirStendec" },
                        "urls": { "1": "https://cdn.frankerfacez.com/emote/720507/1" }
                    },
                    {
                        "id": 720510,
                        "name": "ffzCursed",
                        "width": 32,
                        "height": 32,
                        "modifier": true,
                        "modifier_flags": 16385,
                        "owner": { "display_name": "SirStendec" },
                        "urls": { "1": "https://cdn.frankerfacez.com/emote/720510/1" }
                    },
                    {
                        "id": 720511,
                        "name": "ffzSpin",
                        "width": 32,
                        "height": 32,
                        "modifier": true,
                        "modifier_flags": 129,
                        "owner": { "display_name": "SirStendec" },
                        "urls": { "1": "https://cdn.frankerfacez.com/emote/720511/1" }
                    }
                ]
            }
        }
    })");

    ASSERT_TRUE(jsonDoc.isObject());
    auto emotes = ffz::detail::parseGlobalEmotes(jsonDoc.object());

    ASSERT_TRUE(emotes.contains(EmoteName{"CatBag"}));
    EXPECT_TRUE(emotes.at(EmoteName{"CatBag"})->effects.isEmpty());

    ASSERT_TRUE(emotes.contains(EmoteName{"ffzX"}));
    const auto &ffzX = emotes.at(EmoteName{"ffzX"});
    EXPECT_TRUE(ffzX->effects.has(EmoteEffectFlag::Hidden));
    EXPECT_TRUE(ffzX->effects.has(EmoteEffectFlag::FlipX));

    ASSERT_TRUE(emotes.contains(EmoteName{"ffzY"}));
    const auto &ffzY = emotes.at(EmoteName{"ffzY"});
    EXPECT_TRUE(ffzY->effects.has(EmoteEffectFlag::Hidden));
    EXPECT_TRUE(ffzY->effects.has(EmoteEffectFlag::FlipY));

    ASSERT_TRUE(emotes.contains(EmoteName{"ffzW"}));
    const auto &ffzW = emotes.at(EmoteName{"ffzW"});
    EXPECT_TRUE(ffzW->effects.has(EmoteEffectFlag::Hidden));
    EXPECT_TRUE(ffzW->effects.has(EmoteEffectFlag::GrowX));

    ASSERT_TRUE(emotes.contains(EmoteName{"ffzCursed"}));
    const auto &ffzCursed = emotes.at(EmoteName{"ffzCursed"});
    EXPECT_TRUE(ffzCursed->effects.has(EmoteEffectFlag::Hidden));
    EXPECT_TRUE(ffzCursed->effects.has(EmoteEffectFlag::Cursed));

    // Unimplemented modifiers should not set effect flags yet
    ASSERT_TRUE(emotes.contains(EmoteName{"ffzSpin"}));
    EXPECT_TRUE(emotes.at(EmoteName{"ffzSpin"})->effects.isEmpty());
}

TEST(EmoteEffects, MessageBuilderMerging)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.enableZeroWidthEmotes = true;

    const auto imGlitch =
        makePixmapEmote("imGlitch", makeSolidPixmap(Qt::red, 28, 28));
    const auto emoji =
        makePixmapEmote("😀", makeSolidPixmap(Qt::yellow, 20, 20));
    const auto cvMask =
        makePixmapEmote("cvMask", makeSolidPixmap(Qt::green, 28, 28), true);
    const auto ffzX = makePixmapEmote(
        "ffzX", makeSolidPixmap(Qt::blue, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::FlipX});

    // imGlitch ffzX -> single LayeredEmoteElement with FlipX
    {
        MessageBuilder builder;
        builder.appendEmote(imGlitch);
        builder.appendEmote(ffzX);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);
        const auto *layered =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layered, nullptr);
        EXPECT_EQ(layered->getCleanCopyString(), "imGlitch ffzX");
        EXPECT_TRUE(layered->effects().has(EmoteEffectFlag::FlipX));
        EXPECT_TRUE(layered->effects().has(EmoteEffectFlag::Hidden));
        EXPECT_FALSE(layered->isGigantified());
    }

    // Emoji + ffzX -> single LayeredEmoteElement with FlipX
    {
        MessageBuilder builder;
        builder.emplace<EmoteElement>(emoji, MessageElementFlag::EmojiAll);
        builder.appendEmote(ffzX);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);
        const auto *layered =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layered, nullptr);
        EXPECT_TRUE(layered->effects().has(EmoteEffectFlag::FlipX));
    }

    // Gigantified Twitch emote + ffzX -> preserves gigantified flag
    {
        MessageBuilder builder;
        builder.emplace<EmoteElement>(imGlitch, MessageElementFlag::Emote)
            ->setGigantified(true);
        builder.appendEmote(ffzX);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);
        const auto *layered =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layered, nullptr);
        EXPECT_TRUE(layered->isGigantified());
        EXPECT_TRUE(layered->effects().has(EmoteEffectFlag::FlipX));
    }

    // Repeated ffzX (imGlitch ffzX ffzX) -> idempotent FlipX
    {
        MessageBuilder builder;
        builder.appendEmote(imGlitch);
        builder.appendEmote(ffzX);
        builder.appendEmote(ffzX);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);
        const auto *layered =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layered, nullptr);
        EXPECT_EQ(layered->getCleanCopyString(), "imGlitch ffzX ffzX");
        EXPECT_TRUE(layered->effects().has(EmoteEffectFlag::FlipX));
    }

    // Combined with zero-width emote in both orders
    for (bool maskFirst : {true, false})
    {
        MessageBuilder builder;
        builder.appendEmote(imGlitch);
        if (maskFirst)
        {
            builder.appendEmote(cvMask);
            builder.appendEmote(ffzX);
        }
        else
        {
            builder.appendEmote(ffzX);
            builder.appendEmote(cvMask);
        }
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);
        const auto *layered =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layered, nullptr);
        EXPECT_EQ(layered->getEmotes().size(), 3U);
        EXPECT_TRUE(layered->effects().has(EmoteEffectFlag::FlipX));
    }

    // Standalone ffzX after text -> renders as standalone EmoteElement
    {
        MessageBuilder builder;
        builder.emplace<TextElement>("hello", MessageElementFlag::Text);
        builder.appendEmote(ffzX);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 2U);
        const auto *emoteEl =
            dynamic_cast<const EmoteElement *>(msg->elements[1].get());
        ASSERT_NE(emoteEl, nullptr);
        EXPECT_EQ(emoteEl->getEmote(), ffzX);
    }

    // Setting disabled -> imGlitch and ffzX remain separate EmoteElements
    {
        app.settings.enableEmoteEffects = false;
        MessageBuilder builder;
        builder.appendEmote(imGlitch);
        builder.appendEmote(ffzX);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 2U);
        EXPECT_NE(dynamic_cast<const EmoteElement *>(msg->elements[0].get()),
                  nullptr);
        EXPECT_NE(dynamic_cast<const EmoteElement *>(msg->elements[1].get()),
                  nullptr);
        app.settings.enableEmoteEffects = true;
    }
}

TEST(EmoteEffects, FlipXRenderingAndHiddenSizing)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    const auto red = QColor(255, 0, 0, 255);
    const auto blue = QColor(0, 0, 255, 255);
    const auto green = QColor(0, 255, 0, 255);

    // 4x4 asymmetric emote: left half red, right half blue
    const auto baseEmote =
        makePixmapEmote("imGlitch", makeAsymmetricPixmap(red, blue, 4, 4));
    // Larger 32x32 green ffzX icon that must NOT be drawn or inflate the box
    const auto ffzX = makePixmapEmote(
        "ffzX", makeSolidPixmap(green, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::FlipX});

    MessageBuilder builder;
    builder.appendEmote(baseEmote);
    builder.appendEmote(ffzX);
    auto msg = builder.release();

    ASSERT_EQ(msg->elements.size(), 1U);

    MessageLayoutContainer container;
    MessageColors colors;
    MessageLayoutContext ctx{
        .messageColors = colors,
        .flags = MessageElementFlag::Emote,
        .width = 200,
        .scale = 1.0F,
        .imageScale = 1.0F,
        .selectedChannel = nullptr,
        .message = *msg,
    };

    container.beginLayout(200, 1.0F, 1.0F, {});
    msg->elements[0]->addToContainer(container, ctx);
    container.endLayout();

    auto *layoutElement = findFirstElement(container);
    ASSERT_NE(layoutElement, nullptr);

    // Bounding box must match baseEmote (4x4), NOT ffzX (32x32)
    const QRectF rect = layoutElement->getRect();
    EXPECT_DOUBLE_EQ(rect.width(), 4.0);
    EXPECT_DOUBLE_EQ(rect.height(), 4.0);

    // Paint and verify horizontal flip (left becomes blue, right becomes red, no green overlay)
    QImage canvas(200, 40, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    {
        QPainter painter(&canvas);
        layoutElement->paint(painter, colors);
    }

    const int leftX = static_cast<int>(rect.left());
    const int rightX = static_cast<int>(rect.right()) - 1;
    const int sampleY = static_cast<int>(rect.top()) + 1;

    EXPECT_EQ(canvas.pixelColor(leftX, sampleY), blue);
    EXPECT_EQ(canvas.pixelColor(rightX, sampleY), red);
}

TEST(EmoteEffects, StandaloneFfzXFollowedByFfzXKeepsBaseVisible)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    const auto red = QColor(255, 0, 0, 255);
    const auto blue = QColor(0, 0, 255, 255);
    const auto ffzX = makePixmapEmote(
        "ffzX", makeAsymmetricPixmap(red, blue, 4, 4), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::FlipX});

    MessageBuilder builder;
    builder.appendEmote(ffzX);
    builder.appendEmote(ffzX);
    auto msg = builder.release();

    MessageLayoutContainer container;
    MessageColors colors;
    MessageLayoutContext ctx{
        .messageColors = colors,
        .flags = MessageElementFlag::Emote,
        .width = 200,
        .scale = 1.0F,
        .imageScale = 1.0F,
        .selectedChannel = nullptr,
        .message = *msg,
    };

    container.beginLayout(200, 1.0F, 1.0F, {});
    msg->elements[0]->addToContainer(container, ctx);
    container.endLayout();

    auto *layoutElement = findFirstElement(container);
    ASSERT_NE(layoutElement, nullptr);

    const QRectF rect = layoutElement->getRect();
    QImage canvas(200, 40, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    {
        QPainter painter(&canvas);
        layoutElement->paint(painter, colors);
    }

    const int leftX = static_cast<int>(rect.left());
    const int rightX = static_cast<int>(rect.right()) - 1;
    const int sampleY = static_cast<int>(rect.top()) + 1;

    // Base ffzX icon is drawn (not hidden) and flipped horizontally by the second ffzX
    EXPECT_EQ(canvas.pixelColor(leftX, sampleY), blue);
    EXPECT_EQ(canvas.pixelColor(rightX, sampleY), red);
}

TEST(EmoteEffects, FlipYAndCombinedFlipXYRendering)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    const auto red = QColor(255, 0, 0, 255);
    const auto green = QColor(0, 255, 0, 255);
    const auto blue = QColor(0, 0, 255, 255);
    const auto yellow = QColor(255, 255, 0, 255);

    // 4x4 quadrant pixmap:
    //   TL=red    TR=green
    //   BL=blue   BR=yellow
    QImage quadImg(4, 4, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < 4; ++y)
    {
        for (int x = 0; x < 4; ++x)
        {
            const QColor c =
                (y < 2) ? (x < 2 ? red : green) : (x < 2 ? blue : yellow);
            quadImg.setPixelColor(x, y, c);
        }
    }
    const auto baseEmote =
        makePixmapEmote("imGlitch", QPixmap::fromImage(quadImg));
    const auto ffzX = makePixmapEmote(
        "ffzX", makeSolidPixmap(Qt::black, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::FlipX});
    const auto ffzY = makePixmapEmote(
        "ffzY", makeSolidPixmap(Qt::black, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::FlipY});

    // FlipY only -> TL=blue, TR=yellow, BL=red, BR=green
    {
        MessageBuilder builder;
        builder.appendEmote(baseEmote);
        builder.appendEmote(ffzY);
        auto msg = builder.release();

        MessageLayoutContainer container;
        MessageColors colors;
        MessageLayoutContext ctx{
            .messageColors = colors,
            .flags = MessageElementFlag::Emote,
            .width = 200,
            .scale = 1.0F,
            .imageScale = 1.0F,
            .selectedChannel = nullptr,
            .message = *msg,
        };
        container.beginLayout(200, 1.0F, 1.0F, {});
        msg->elements[0]->addToContainer(container, ctx);
        container.endLayout();

        auto *layoutElement = findFirstElement(container);
        ASSERT_NE(layoutElement, nullptr);
        const QRectF rect = layoutElement->getRect();

        QImage canvas(200, 40, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        {
            QPainter painter(&canvas);
            layoutElement->paint(painter, colors);
        }

        const int lx = static_cast<int>(rect.left());
        const int rx = static_cast<int>(rect.right()) - 1;
        const int ty = static_cast<int>(rect.top());
        const int by = static_cast<int>(rect.bottom()) - 1;

        EXPECT_EQ(canvas.pixelColor(lx, ty), blue);
        EXPECT_EQ(canvas.pixelColor(rx, ty), yellow);
        EXPECT_EQ(canvas.pixelColor(lx, by), red);
        EXPECT_EQ(canvas.pixelColor(rx, by), green);
    }

    // FlipX + FlipY -> TL=yellow, TR=blue, BL=green, BR=red
    {
        MessageBuilder builder;
        builder.appendEmote(baseEmote);
        builder.appendEmote(ffzX);
        builder.appendEmote(ffzY);
        auto msg = builder.release();

        MessageLayoutContainer container;
        MessageColors colors;
        MessageLayoutContext ctx{
            .messageColors = colors,
            .flags = MessageElementFlag::Emote,
            .width = 200,
            .scale = 1.0F,
            .imageScale = 1.0F,
            .selectedChannel = nullptr,
            .message = *msg,
        };
        container.beginLayout(200, 1.0F, 1.0F, {});
        msg->elements[0]->addToContainer(container, ctx);
        container.endLayout();

        auto *layoutElement = findFirstElement(container);
        ASSERT_NE(layoutElement, nullptr);
        const QRectF rect = layoutElement->getRect();

        QImage canvas(200, 40, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        {
            QPainter painter(&canvas);
            layoutElement->paint(painter, colors);
        }

        const int lx = static_cast<int>(rect.left());
        const int rx = static_cast<int>(rect.right()) - 1;
        const int ty = static_cast<int>(rect.top());
        const int by = static_cast<int>(rect.bottom()) - 1;

        EXPECT_EQ(canvas.pixelColor(lx, ty), yellow);
        EXPECT_EQ(canvas.pixelColor(rx, ty), blue);
        EXPECT_EQ(canvas.pixelColor(lx, by), green);
        EXPECT_EQ(canvas.pixelColor(rx, by), red);
    }
}

TEST(EmoteEffects, GrowXDoublesWidthAndIsIdempotent)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    const auto red = QColor(255, 0, 0, 255);
    const auto blue = QColor(0, 0, 255, 255);
    const auto baseEmote =
        makePixmapEmote("imGlitch", makeAsymmetricPixmap(red, blue, 4, 4));
    const auto ffzW = makePixmapEmote(
        "ffzW", makeSolidPixmap(Qt::green, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::GrowX});

    for (int repeat : {1, 2})
    {
        MessageBuilder builder;
        builder.appendEmote(baseEmote);
        for (int i = 0; i < repeat; ++i)
        {
            builder.appendEmote(ffzW);
        }
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);

        MessageLayoutContainer container;
        MessageColors colors;
        MessageLayoutContext ctx{
            .messageColors = colors,
            .flags = MessageElementFlag::Emote,
            .width = 200,
            .scale = 1.0F,
            .imageScale = 1.0F,
            .selectedChannel = nullptr,
            .message = *msg,
        };
        container.beginLayout(200, 1.0F, 1.0F, {});
        msg->elements[0]->addToContainer(container, ctx);
        container.endLayout();

        auto *layoutElement = findFirstElement(container);
        ASSERT_NE(layoutElement, nullptr);

        // Width doubles (4 -> 8) and stays 8 even when ffzW is repeated; height stays 4
        const QRectF rect = layoutElement->getRect();
        EXPECT_DOUBLE_EQ(rect.width(), 8.0);
        EXPECT_DOUBLE_EQ(rect.height(), 4.0);

        QImage canvas(200, 40, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        {
            QPainter painter(&canvas);
            layoutElement->paint(painter, colors);
        }

        const int leftX = static_cast<int>(rect.left());
        const int rightX = static_cast<int>(rect.right()) - 1;
        const int sampleY = static_cast<int>(rect.top()) + 1;

        EXPECT_EQ(canvas.pixelColor(leftX, sampleY), red);
        EXPECT_EQ(canvas.pixelColor(rightX, sampleY), blue);
    }
}

TEST(EmoteEffects, CursedFilterMatchesCssAndPreservesAlpha)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    // 8x1 test strip covering key points of grayscale(1) brightness(0.7) contrast(2.5)
    QImage strip(8, 1, QImage::Format_ARGB32);
    strip.setPixelColor(0, 0, QColor(100, 100, 100, 255));  // crushed -> 0
    strip.setPixelColor(1, 0, QColor(128, 128, 128, 255));  // -> 33
    strip.setPixelColor(2, 0, QColor(200, 200, 200, 255));  // -> 159
    strip.setPixelColor(3, 0, QColor(255, 255, 255, 255));  // -> 255
    strip.setPixelColor(4, 0,
                        QColor(0, 255, 0, 255));  // BT.709 L=182.376 -> 128
    strip.setPixelColor(5, 0, QColor(255, 0, 0, 255));  // BT.709 L=54.213 -> 0
    strip.setPixelColor(6, 0,
                        QColor(255, 255, 255, 0));  // transparent -> alpha 0
    strip.setPixelColor(
        7, 0,
        QColor(255, 255, 255, 128));  // semi-transparent white -> stays white

    const auto baseEmote =
        makePixmapEmote("imGlitch", QPixmap::fromImage(strip));
    const auto ffzCursed = makePixmapEmote(
        "ffzCursed", makeSolidPixmap(Qt::magenta, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Cursed});

    MessageBuilder builder;
    builder.appendEmote(baseEmote);
    builder.appendEmote(ffzCursed);
    auto msg = builder.release();

    MessageLayoutContainer container;
    MessageColors colors;
    MessageLayoutContext ctx{
        .messageColors = colors,
        .flags = MessageElementFlag::Emote,
        .width = 200,
        .scale = 1.0F,
        .imageScale = 1.0F,
        .selectedChannel = nullptr,
        .message = *msg,
    };
    container.beginLayout(200, 1.0F, 1.0F, {});
    msg->elements[0]->addToContainer(container, ctx);
    container.endLayout();

    auto *layoutElement = findFirstElement(container);
    ASSERT_NE(layoutElement, nullptr);

    const QRectF rect = layoutElement->getRect();
    EXPECT_DOUBLE_EQ(rect.width(), 8.0);
    EXPECT_DOUBLE_EQ(rect.height(), 1.0);

    QImage canvas(200, 40, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    {
        QPainter painter(&canvas);
        layoutElement->paint(painter, colors);
    }

    const int x0 = static_cast<int>(rect.left());
    const int y0 = static_cast<int>(rect.top());

    EXPECT_EQ(canvas.pixelColor(x0 + 0, y0), QColor(0, 0, 0, 255));
    EXPECT_EQ(canvas.pixelColor(x0 + 1, y0), QColor(33, 33, 33, 255));
    EXPECT_EQ(canvas.pixelColor(x0 + 2, y0), QColor(159, 159, 159, 255));
    EXPECT_EQ(canvas.pixelColor(x0 + 3, y0), QColor(255, 255, 255, 255));
    EXPECT_EQ(canvas.pixelColor(x0 + 4, y0), QColor(128, 128, 128, 255));
    EXPECT_EQ(canvas.pixelColor(x0 + 5, y0), QColor(0, 0, 0, 255));
    EXPECT_EQ(canvas.pixelColor(x0 + 6, y0).alpha(), 0);

    const QColor semiWhite = canvas.pixelColor(x0 + 7, y0);
    EXPECT_EQ(semiWhite.alpha(), 128);
    EXPECT_GE(semiWhite.red(), 254);
    EXPECT_GE(semiWhite.green(), 254);
    EXPECT_GE(semiWhite.blue(), 254);
}

TEST(EmoteEffects, CombinedAllFourEffects)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    // 4x4 pixmap: top-left bright green (cursed -> 128), rest pure red (cursed -> 0)
    QImage img(4, 4, QImage::Format_ARGB32_Premultiplied);
    img.fill(QColor(255, 0, 0, 255));
    for (int y = 0; y < 2; ++y)
    {
        for (int x = 0; x < 2; ++x)
        {
            img.setPixelColor(x, y, QColor(0, 255, 0, 255));
        }
    }

    const auto baseEmote = makePixmapEmote("imGlitch", QPixmap::fromImage(img));
    const auto ffzX = makePixmapEmote(
        "ffzX", makeSolidPixmap(Qt::black, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::FlipX});
    const auto ffzY = makePixmapEmote(
        "ffzY", makeSolidPixmap(Qt::black, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::FlipY});
    const auto ffzW = makePixmapEmote(
        "ffzW", makeSolidPixmap(Qt::black, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::GrowX});
    const auto ffzCursed = makePixmapEmote(
        "ffzCursed", makeSolidPixmap(Qt::black, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Cursed});

    MessageBuilder builder;
    builder.appendEmote(baseEmote);
    builder.appendEmote(ffzX);
    builder.appendEmote(ffzY);
    builder.appendEmote(ffzW);
    builder.appendEmote(ffzCursed);
    auto msg = builder.release();

    ASSERT_EQ(msg->elements.size(), 1U);
    const auto *layered =
        dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
    ASSERT_NE(layered, nullptr);
    EXPECT_EQ(layered->getCleanCopyString(),
              "imGlitch ffzX ffzY ffzW ffzCursed");

    MessageLayoutContainer container;
    MessageColors colors;
    MessageLayoutContext ctx{
        .messageColors = colors,
        .flags = MessageElementFlag::Emote,
        .width = 200,
        .scale = 1.0F,
        .imageScale = 1.0F,
        .selectedChannel = nullptr,
        .message = *msg,
    };
    container.beginLayout(200, 1.0F, 1.0F, {});
    msg->elements[0]->addToContainer(container, ctx);
    container.endLayout();

    auto *layoutElement = findFirstElement(container);
    ASSERT_NE(layoutElement, nullptr);

    const QRectF rect = layoutElement->getRect();
    EXPECT_DOUBLE_EQ(rect.width(), 8.0);
    EXPECT_DOUBLE_EQ(rect.height(), 4.0);

    QImage canvas(200, 40, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    {
        QPainter painter(&canvas);
        layoutElement->paint(painter, colors);
    }

    // Top-left green moved to bottom-right after FlipX+FlipY and became gray(128) after Cursed;
    // top-left is now red -> gray(0).
    const int lx = static_cast<int>(rect.left());
    const int rx = static_cast<int>(rect.right()) - 1;
    const int ty = static_cast<int>(rect.top());
    const int by = static_cast<int>(rect.bottom()) - 1;

    EXPECT_EQ(canvas.pixelColor(lx, ty), QColor(0, 0, 0, 255));
    EXPECT_EQ(canvas.pixelColor(rx, by), QColor(128, 128, 128, 255));
}

TEST(EmoteEffects, ParseBttvGlobalEmotes)
{
    EmoteEffectsMockApp app;

    const auto jsonDoc = QJsonDocument::fromJson(R"([
        {"id": "54fa8f1401e468494b85b537", "code": ":tf:", "imageType": "png", "animated": false, "modifier": false},
        {"id": "64e3b31920cb0d25d950a9f9", "code": "w!", "imageType": "png", "animated": false, "modifier": true},
        {"id": "6468f845aee1f7f47567709b", "code": "h!", "imageType": "png", "animated": false, "modifier": true},
        {"id": "6468f89caee1f7f4756770c2", "code": "v!", "imageType": "png", "animated": false, "modifier": true},
        {"id": "6468f8d1aee1f7f4756770cf", "code": "z!", "imageType": "png", "animated": false, "modifier": true},
        {"id": "6468f7acaee1f7f47567708e", "code": "c!", "imageType": "png", "animated": false, "modifier": true},
        {"id": "6468f869aee1f7f4756770a8", "code": "l!", "imageType": "png", "animated": false, "modifier": true},
        {"id": "6468f883aee1f7f4756770b5", "code": "r!", "imageType": "png", "animated": false, "modifier": true},
        {"id": "65cbe7dbaed093b2eaf87c65", "code": "p!", "imageType": "png", "animated": false, "modifier": true},
        {"id": "662953eeea369c0ece39eb93", "code": "s!", "imageType": "png", "animated": false, "modifier": true}
    ])");

    ASSERT_TRUE(jsonDoc.isArray());
    EmoteMap emptyCurrent;
    auto [outcome, emotes] =
        bttv::detail::parseGlobalEmotes(jsonDoc.array(), emptyCurrent);
    ASSERT_TRUE(outcome);

    ASSERT_TRUE(emotes.contains(EmoteName{":tf:"}));
    EXPECT_TRUE(emotes.at(EmoteName{":tf:"})->effects.isEmpty());

    const std::vector<std::pair<QString, EmoteEffectFlag>> expected{
        {"w!", EmoteEffectFlag::GrowX},
        {"h!", EmoteEffectFlag::FlipX},
        {"v!", EmoteEffectFlag::FlipY},
        {"z!", EmoteEffectFlag::ZeroSpace},
        {"c!", EmoteEffectFlag::Cursed},
        {"l!", EmoteEffectFlag::RotateLeft},
        {"r!", EmoteEffectFlag::RotateRight},
        {"p!", EmoteEffectFlag::Party},
        {"s!", EmoteEffectFlag::Shake},
    };
    for (const auto &[code, flag] : expected)
    {
        ASSERT_TRUE(emotes.contains(EmoteName{code})) << code.toStdString();
        const auto &emote = emotes.at(EmoteName{code});
        EXPECT_TRUE(emote->effects.has(EmoteEffectFlag::Hidden));
        EXPECT_TRUE(emote->effects.has(EmoteEffectFlag::Prefix));
        EXPECT_TRUE(emote->effects.has(flag));
    }
}

TEST(EmoteEffects, BttvPrefixMessageBuilderMerging)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.enableZeroWidthEmotes = true;

    const auto imGlitch =
        makePixmapEmote("imGlitch", makeSolidPixmap(Qt::red, 28, 28));
    const auto emoji =
        makePixmapEmote("😀", makeSolidPixmap(Qt::yellow, 20, 20));
    const auto cvMask =
        makePixmapEmote("cvMask", makeSolidPixmap(Qt::green, 28, 28), true);
    const auto bttvH = makePixmapEmote(
        "h!", makeSolidPixmap(Qt::blue, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::FlipX});
    const auto bttvP = makePixmapEmote(
        "p!", makeSolidPixmap(Qt::blue, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::Party});
    const auto bttvS = makePixmapEmote(
        "s!", makeSolidPixmap(Qt::blue, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::Shake});
    const auto bttvW = makePixmapEmote(
        "w!", makeSolidPixmap(Qt::blue, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::GrowX});
    const auto ffzY = makePixmapEmote(
        "ffzY", makeSolidPixmap(Qt::blue, 32, 32), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::FlipY});

    // h! imGlitch -> single LayeredEmoteElement with FlipX and original copy order
    {
        MessageBuilder builder;
        builder.appendEmote(bttvH);
        builder.appendEmote(imGlitch);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);
        const auto *layered =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layered, nullptr);
        EXPECT_EQ(layered->getCleanCopyString(), "h! imGlitch");
        EXPECT_EQ(layered->getEmotes()[0].ptr, imGlitch);
        EXPECT_TRUE(layered->effects().has(EmoteEffectFlag::FlipX));
    }

    // Multiple BTTV prefixes + FFZ suffix: p! s! w! h! imGlitch ffzY
    {
        MessageBuilder builder;
        builder.appendEmote(bttvP);
        builder.appendEmote(bttvS);
        builder.appendEmote(bttvW);
        builder.appendEmote(bttvH);
        builder.appendEmote(imGlitch);
        builder.appendEmote(ffzY);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);
        const auto *layered =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layered, nullptr);
        EXPECT_EQ(layered->getCleanCopyString(), "p! s! w! h! imGlitch ffzY");
        EXPECT_TRUE(layered->effects().hasAll(
            EmoteEffectFlag::Party, EmoteEffectFlag::Shake,
            EmoteEffectFlag::GrowX, EmoteEffectFlag::FlipX,
            EmoteEffectFlag::FlipY));
    }

    // BTTV prefix + zero-width overlay: h! imGlitch cvMask
    {
        MessageBuilder builder;
        builder.appendEmote(bttvH);
        builder.appendEmote(imGlitch);
        builder.appendEmote(cvMask);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 1U);
        const auto *layered =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layered, nullptr);
        EXPECT_EQ(layered->getCleanCopyString(), "h! imGlitch cvMask");
        EXPECT_TRUE(layered->effects().has(EmoteEffectFlag::FlipX));
    }

    // BTTV prefix + Emoji and Gigantified emote
    {
        MessageBuilder builder;
        builder.appendEmote(bttvH);
        builder.appendTargetEmote(emoji, MessageElementFlag::EmojiAll);
        builder.appendEmote(bttvW);
        builder.appendTargetEmote(imGlitch, MessageElementFlag::Emote, true,
                                  true);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 2U);
        const auto *layeredEmoji =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[0].get());
        ASSERT_NE(layeredEmoji, nullptr);
        EXPECT_TRUE(layeredEmoji->effects().has(EmoteEffectFlag::FlipX));

        const auto *layeredGig =
            dynamic_cast<const LayeredEmoteElement *>(msg->elements[1].get());
        ASSERT_NE(layeredGig, nullptr);
        EXPECT_TRUE(layeredGig->isGigantified());
        EXPECT_TRUE(layeredGig->effects().has(EmoteEffectFlag::GrowX));
    }

    // Standalone prefix before text ("hello h! world") flushes in place without merging text
    {
        MessageBuilder builder;
        builder.appendOrEmplaceText("hello", MessageColor::Text);
        builder.appendEmote(bttvH);
        builder.appendOrEmplaceText("world", MessageColor::Text);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 3U);
        EXPECT_NE(dynamic_cast<const TextElement *>(msg->elements[0].get()),
                  nullptr);
        const auto *standalone =
            dynamic_cast<const EmoteElement *>(msg->elements[1].get());
        ASSERT_NE(standalone, nullptr);
        EXPECT_EQ(standalone->getEmote(), bttvH);
        EXPECT_NE(dynamic_cast<const TextElement *>(msg->elements[2].get()),
                  nullptr);
    }

    // Trailing prefix at end of message ("hello h!") flushes on release()
    {
        MessageBuilder builder;
        builder.appendOrEmplaceText("hello", MessageColor::Text);
        builder.appendEmote(bttvH);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 2U);
        const auto *standalone =
            dynamic_cast<const EmoteElement *>(msg->elements[1].get());
        ASSERT_NE(standalone, nullptr);
        EXPECT_EQ(standalone->getEmote(), bttvH);
    }

    // Setting disabled -> h! imGlitch stays as two separate EmoteElements
    {
        app.settings.enableEmoteEffects = false;
        MessageBuilder builder;
        builder.appendEmote(bttvH);
        builder.appendEmote(imGlitch);
        auto msg = builder.release();

        ASSERT_EQ(msg->elements.size(), 2U);
        EXPECT_NE(dynamic_cast<const EmoteElement *>(msg->elements[0].get()),
                  nullptr);
        EXPECT_NE(dynamic_cast<const EmoteElement *>(msg->elements[1].get()),
                  nullptr);
        app.settings.enableEmoteEffects = true;
    }
}

TEST(EmoteEffects, ZeroSpaceLayout)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    const auto imGlitch =
        makePixmapEmote("imGlitch", makeSolidPixmap(Qt::red, 10, 10));
    const auto bttvZ = makePixmapEmote(
        "z!", makeSolidPixmap(Qt::blue, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::ZeroSpace});

    auto layoutTwoEmotes = [&](bool useZeroSpace, bool removeSpacesSetting) {
        app.settings.removeSpacesBetweenEmotes = removeSpacesSetting;
        MessageBuilder builder;
        builder.appendEmote(imGlitch);
        if (useZeroSpace)
        {
            builder.appendEmote(bttvZ);
        }
        builder.appendEmote(imGlitch);
        auto msg = builder.release();

        MessageLayoutContainer container;
        MessageColors colors;
        MessageLayoutContext ctx{
            .messageColors = colors,
            .flags = MessageElementFlag::Emote,
            .width = 200,
            .scale = 1.0F,
            .imageScale = 1.0F,
            .selectedChannel = nullptr,
            .message = *msg,
        };
        container.beginLayout(200, 1.0F, 1.0F, {});
        for (const auto &el : msg->elements)
        {
            el->addToContainer(container, ctx);
        }
        container.endLayout();

        auto *first = findFirstElement(container);
        EXPECT_NE(first, nullptr);
        const QRectF firstRect = first->getRect();
        // Find the second element just to the right of firstRect
        MessageLayoutElement *second = nullptr;
        for (int x = static_cast<int>(firstRect.right()); x < 80; ++x)
        {
            auto *cand = container.getElementAt(
                QPointF(x + 0.5, firstRect.center().y()));
            if (cand != nullptr && cand != first)
            {
                second = cand;
                break;
            }
        }
        EXPECT_NE(second, nullptr);
        return std::pair{firstRect, second ? second->getRect() : QRectF{}};
    };

    // Normal: positive space gap between the two emotes
    {
        auto [r1, r2] = layoutTwoEmotes(false, false);
        EXPECT_GT(r2.left(), r1.right());
    }

    // With z!: zero gap between the two emotes
    {
        auto [r1, r2] = layoutTwoEmotes(true, false);
        EXPECT_DOUBLE_EQ(r2.left(), r1.right());
    }

    // With both z! AND removeSpacesBetweenEmotes: still exact zero gap (no double-subtraction)
    {
        auto [r1, r2] = layoutTwoEmotes(true, true);
        EXPECT_DOUBLE_EQ(r2.left(), r1.right());
    }

    // z! right after a Username header element must NOT strip the space after `username:`
    {
        app.settings.removeSpacesBetweenEmotes = false;
        MessageBuilder builder;
        builder.emplace<TextElement>("user:", MessageElementFlag::Username,
                                     MessageColor::Text);
        builder.appendEmote(bttvZ);
        builder.appendEmote(imGlitch);
        auto msg = builder.release();

        MessageLayoutContainer container;
        MessageColors colors;
        MessageLayoutContext ctx{
            .messageColors = colors,
            .flags = MessageElementFlags{MessageElementFlag::Username,
                                         MessageElementFlag::Emote},
            .width = 200,
            .scale = 1.0F,
            .imageScale = 1.0F,
            .selectedChannel = nullptr,
            .message = *msg,
        };
        container.beginLayout(200, 1.0F, 1.0F, {});
        for (const auto &el : msg->elements)
        {
            el->addToContainer(container, ctx);
        }
        container.endLayout();

        auto *userElem = findFirstElement(container);
        ASSERT_NE(userElem, nullptr);
        const QRectF userRect = userElem->getRect();
        MessageLayoutElement *emoteElem = nullptr;
        for (int x = static_cast<int>(userRect.right()); x < 120; ++x)
        {
            auto *cand =
                container.getElementAt(QPointF(x + 0.5, userRect.center().y()));
            if (cand != nullptr && cand != userElem)
            {
                emoteElem = cand;
                break;
            }
        }
        ASSERT_NE(emoteElem, nullptr);
        EXPECT_GT(emoteElem->getRect().left(), userRect.right());
    }
}

TEST(EmoteEffects, RotateLeftRightAndMaxWidthClamping)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    const auto red = QColor(255, 0, 0, 255);
    const auto green = QColor(0, 255, 0, 255);
    const auto blue = QColor(0, 0, 255, 255);
    const auto yellow = QColor(255, 255, 0, 255);

    // 4x4 quadrant pixmap: TL=red, TR=green, BL=blue, BR=yellow
    QImage quadImg(4, 4, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < 4; ++y)
    {
        for (int x = 0; x < 4; ++x)
        {
            const QColor c =
                (y < 2) ? (x < 2 ? red : green) : (x < 2 ? blue : yellow);
            quadImg.setPixelColor(x, y, c);
        }
    }
    const auto quadEmote =
        makePixmapEmote("imGlitch", QPixmap::fromImage(quadImg));
    const auto wideEmote =
        makePixmapEmote("imGlitch", makeSolidPixmap(red, 56, 28));
    const auto bttvL = makePixmapEmote(
        "l!", makeSolidPixmap(Qt::black, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::RotateLeft});
    const auto bttvR = makePixmapEmote(
        "r!", makeSolidPixmap(Qt::black, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::RotateRight});

    auto paintWith = [&](const EmotePtr &target,
                         const std::vector<EmotePtr> &prefixes) {
        MessageBuilder builder;
        for (const auto &p : prefixes)
        {
            builder.appendEmote(p);
        }
        builder.appendEmote(target);
        auto msg = builder.release();

        MessageLayoutContainer container;
        MessageColors colors;
        MessageLayoutContext ctx{
            .messageColors = colors,
            .flags = MessageElementFlag::Emote,
            .width = 200,
            .scale = 1.0F,
            .imageScale = 1.0F,
            .selectedChannel = nullptr,
            .message = *msg,
        };
        container.beginLayout(200, 1.0F, 1.0F, {});
        msg->elements[0]->addToContainer(container, ctx);
        container.endLayout();

        auto *elem = findFirstElement(container);
        EXPECT_NE(elem, nullptr);
        const QRectF rect = elem->getRect();

        QImage canvas(200, 60, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        {
            QPainter painter(&canvas);
            elem->paint(painter, colors);
        }
        return std::pair{rect, canvas};
    };

    // l! (-90 deg CCW): TL=green, TR=yellow, BL=red, BR=blue
    {
        auto [rect, canvas] = paintWith(quadEmote, {bttvL});
        const int lx = static_cast<int>(rect.left());
        const int rx = static_cast<int>(rect.right()) - 1;
        const int ty = static_cast<int>(rect.top());
        const int by = static_cast<int>(rect.bottom()) - 1;

        EXPECT_EQ(canvas.pixelColor(lx, ty), green);
        EXPECT_EQ(canvas.pixelColor(rx, ty), yellow);
        EXPECT_EQ(canvas.pixelColor(lx, by), red);
        EXPECT_EQ(canvas.pixelColor(rx, by), blue);
    }

    // r! (+90 deg CW): TL=blue, TR=red, BL=yellow, BR=green
    {
        auto [rect, canvas] = paintWith(quadEmote, {bttvR});
        const int lx = static_cast<int>(rect.left());
        const int rx = static_cast<int>(rect.right()) - 1;
        const int ty = static_cast<int>(rect.top());
        const int by = static_cast<int>(rect.bottom()) - 1;

        EXPECT_EQ(canvas.pixelColor(lx, ty), blue);
        EXPECT_EQ(canvas.pixelColor(rx, ty), red);
        EXPECT_EQ(canvas.pixelColor(lx, by), yellow);
        EXPECT_EQ(canvas.pixelColor(rx, by), green);
    }

    // l! r! cancels out back to 0 deg
    {
        auto [rect, canvas] = paintWith(quadEmote, {bttvL, bttvR});
        const int lx = static_cast<int>(rect.left());
        const int rx = static_cast<int>(rect.right()) - 1;
        const int ty = static_cast<int>(rect.top());
        const int by = static_cast<int>(rect.bottom()) - 1;

        EXPECT_EQ(canvas.pixelColor(lx, ty), red);
        EXPECT_EQ(canvas.pixelColor(rx, ty), green);
        EXPECT_EQ(canvas.pixelColor(lx, by), blue);
        EXPECT_EQ(canvas.pixelColor(rx, by), yellow);
    }

    // Wide emote (56x28) clamped to max-width 28 -> 28x14 pre-rotation -> 14x28 post-rotation
    {
        auto [rect, canvas] = paintWith(wideEmote, {bttvL});
        EXPECT_DOUBLE_EQ(rect.width(), 14.0);
        EXPECT_DOUBLE_EQ(rect.height(), 28.0);
    }
}

TEST(EmoteEffects, PartyAndShakeAnimatedRendering)
{
    EmoteEffectsMockApp app;
    app.settings.enableEmoteEffects = true;
    app.settings.emoteScale = 1.0F;

    const auto red = QColor(255, 0, 0, 255);
    const auto bttvP = makePixmapEmote(
        "p!", makeSolidPixmap(Qt::black, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::Party});
    const auto bttvS = makePixmapEmote(
        "s!", makeSolidPixmap(Qt::black, 28, 28), false,
        EmoteEffectFlags{EmoteEffectFlag::Hidden, EmoteEffectFlag::Prefix,
                         EmoteEffectFlag::Shake});

    // Party: paint() draws nothing (no static ghost), paintAnimated() draws sepia(0.5)+hue(0)+saturate(2.5)
    {
        QImage img(2, 1, QImage::Format_ARGB32);
        img.setPixelColor(0, 0, QColor(128, 128, 128, 255));
        img.setPixelColor(1, 0, QColor(255, 255, 255, 0));
        const auto emote = makePixmapEmote("imGlitch", QPixmap::fromImage(img));

        MessageBuilder builder;
        builder.appendEmote(bttvP);
        builder.appendEmote(emote);
        auto msg = builder.release();

        MessageLayoutContainer container;
        MessageColors colors;
        MessageLayoutContext ctx{
            .messageColors = colors,
            .flags = MessageElementFlag::Emote,
            .width = 200,
            .scale = 1.0F,
            .imageScale = 1.0F,
            .selectedChannel = nullptr,
            .message = *msg,
        };
        container.beginLayout(200, 1.0F, 1.0F, {});
        msg->elements[0]->addToContainer(container, ctx);
        container.endLayout();

        auto *elem = findFirstElement(container);
        ASSERT_NE(elem, nullptr);
        const QRectF rect = elem->getRect();
        const int x0 = static_cast<int>(rect.left());
        const int y0 = static_cast<int>(rect.top());

        // Static paint must NOT draw into the buffer
        QImage staticCanvas(200, 40, QImage::Format_ARGB32_Premultiplied);
        staticCanvas.fill(Qt::transparent);
        {
            QPainter painter(&staticCanvas);
            elem->paint(painter, colors);
        }
        EXPECT_EQ(staticCanvas.pixelColor(x0, y0).alpha(), 0);

        // Animated paint draws at t=0 (sepia(0.5) hue-rotate(0) saturate(2.5) on gray 128 -> (163, 140, 97))
        QImage animCanvas(200, 40, QImage::Format_ARGB32_Premultiplied);
        animCanvas.fill(Qt::transparent);
        bool animated = false;
        {
            QPainter painter(&animCanvas);
            animated = elem->paintAnimated(painter, 0.0);
        }
        EXPECT_TRUE(animated);

        const QColor c = animCanvas.pixelColor(x0, y0);
        EXPECT_EQ(c.alpha(), 255);
        EXPECT_NEAR(c.red(), 163, 1);
        EXPECT_NEAR(c.green(), 140, 1);
        EXPECT_NEAR(c.blue(), 97, 1);
        EXPECT_EQ(animCanvas.pixelColor(x0 + 1, y0).alpha(), 0);
    }

    // Shake: paint() draws nothing, paintAnimated() at t=0 offsets by SHAKE_OFFSETS[0] = (+2, 0)
    {
        const auto emote =
            makePixmapEmote("imGlitch", makeSolidPixmap(red, 4, 4));

        MessageBuilder builder;
        builder.appendEmote(bttvS);
        builder.appendEmote(emote);
        auto msg = builder.release();

        MessageLayoutContainer container;
        MessageColors colors;
        MessageLayoutContext ctx{
            .messageColors = colors,
            .flags = MessageElementFlag::Emote,
            .width = 200,
            .scale = 1.0F,
            .imageScale = 1.0F,
            .selectedChannel = nullptr,
            .message = *msg,
        };
        container.beginLayout(200, 1.0F, 1.0F, {});
        msg->elements[0]->addToContainer(container, ctx);
        container.endLayout();

        auto *elem = findFirstElement(container);
        ASSERT_NE(elem, nullptr);
        const QRectF rect = elem->getRect();
        const int x0 = static_cast<int>(rect.left());
        const int y0 = static_cast<int>(rect.top()) + 1;

        QImage staticCanvas(200, 40, QImage::Format_ARGB32_Premultiplied);
        staticCanvas.fill(Qt::transparent);
        {
            QPainter painter(&staticCanvas);
            elem->paint(painter, colors);
        }
        EXPECT_EQ(staticCanvas.pixelColor(x0, y0).alpha(), 0);

        QImage animCanvas(200, 40, QImage::Format_ARGB32_Premultiplied);
        animCanvas.fill(Qt::transparent);
        bool animated = false;
        {
            QPainter painter(&animCanvas);
            animated = elem->paintAnimated(painter, 0.0);
        }
        EXPECT_TRUE(animated);

        // Shifted +2px right: original x0 is now transparent, x0+2 and x0+5 are red
        EXPECT_EQ(animCanvas.pixelColor(x0, y0).alpha(), 0);
        EXPECT_EQ(animCanvas.pixelColor(x0 + 2, y0), red);
        EXPECT_EQ(animCanvas.pixelColor(x0 + 5, y0), red);
    }
}
