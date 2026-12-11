// SPDX-FileCopyrightText: 2018 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "messages/layouts/MessageLayoutElement.hpp"

#include "Application.hpp"
#include "common/Literals.hpp"
#include "controllers/emotes/EmoteController.hpp"
#include "messages/Emote.hpp"
#include "messages/Image.hpp"
#include "messages/layouts/MessageLayoutContext.hpp"
#include "messages/MessageElement.hpp"
#include "providers/seventv/paints/PaintDropShadow.hpp"
#include "providers/seventv/SeventvPaints.hpp"
#include "providers/twitch/TwitchEmotes.hpp"
#include "singletons/helper/GifTimer.hpp"
#include "singletons/Settings.hpp"
#include "util/DebugCount.hpp"

#include <QDebug>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsPixmapItem>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPixmapCache>
#include <QStringBuilder>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace {

using namespace chatterino::literals;

const QChar RTL_EMBED(0x202B);

constexpr unsigned long PARTY_DURATION_MS = 1500;
constexpr int PARTY_STEPS = 30;
constexpr unsigned long SHAKE_DURATION_MS = 500;
constexpr unsigned long SHAKE_STEP_MS = 50;

// Exact keyframes for `animation: bttv-emote-modifier-shake 500ms step-start infinite`
constexpr std::array<QPointF, 10> SHAKE_OFFSETS = {{
    {2.0, 0.0},    // 10%  (0..49ms)
    {1.0, -2.0},   // 20%  (50..99ms)
    {-2.0, 1.0},   // 30%  (100..149ms)
    {0.0, -1.0},   // 40%  (150..199ms)
    {2.0, 2.0},    // 50%  (200..249ms)
    {-1.0, -1.0},  // 60%  (250..299ms)
    {-2.0, 2.0},   // 70%  (300..349ms)
    {2.0, 1.0},    // 80%  (350..399ms)
    {-1.0, -2.0},  // 90%  (400..449ms)
    {1.0, 0.0},    // 100% (450..499ms)
}};

void alignRectBottomCenter(QRectF &rect, const QRectF &reference)
{
    QPointF newCenter(reference.center().x(),
                      reference.bottom() - (rect.height() / 2.0));
    rect.moveCenter(newCenter);
}

unsigned long getAnimationPositionMs()
{
    if (auto *emotes = chatterino::getApp()->getEmotes())
    {
        if (auto *timer = emotes->getGIFTimer())
        {
            return timer->position();
        }
    }
    return 0;
}

QPixmap applyEmotePixelFilters(const QPixmap &source,
                               chatterino::EmoteEffectFlags effects,
                               int hueBucket)
{
    if (source.isNull())
    {
        return source;
    }

    const bool cursed = effects.has(chatterino::EmoteEffectFlag::Cursed);
    const bool party = effects.has(chatterino::EmoteEffectFlag::Party);
    const int filterMask = (cursed ? 1 : 0) | (party ? 2 : 0);
    const int effectiveBucket = party ? hueBucket : 0;

    const QString cacheKey = u"c2:effect:f:"_s % QString::number(filterMask) %
                             u':' % QString::number(effectiveBucket) % u':' %
                             QString::number(source.cacheKey());
    QPixmap cached;
    if (QPixmapCache::find(cacheKey, &cached))
    {
        return cached;
    }

    float h00 = 1.0F;
    float h01 = 0.0F;
    float h02 = 0.0F;
    float h10 = 0.0F;
    float h11 = 1.0F;
    float h12 = 0.0F;
    float h20 = 0.0F;
    float h21 = 0.0F;
    float h22 = 1.0F;
    if (party)
    {
        const float hueRad = static_cast<float>(effectiveBucket) *
                             (2.0F * std::numbers::pi_v<float> /
                              static_cast<float>(PARTY_STEPS));
        const float cosA = std::cos(hueRad);
        const float sinA = std::sin(hueRad);
        h00 = 0.213F + (0.787F * cosA) - (0.213F * sinA);
        h01 = 0.715F - (0.715F * cosA) - (0.715F * sinA);
        h02 = 0.072F - (0.072F * cosA) + (0.928F * sinA);
        h10 = 0.213F - (0.213F * cosA) + (0.143F * sinA);
        h11 = 0.715F + (0.285F * cosA) + (0.140F * sinA);
        h12 = 0.072F - (0.072F * cosA) - (0.283F * sinA);
        h20 = 0.213F - (0.213F * cosA) - (0.787F * sinA);
        h21 = 0.715F - (0.715F * cosA) + (0.715F * sinA);
        h22 = 0.072F + (0.928F * cosA) + (0.072F * sinA);
    }

    QImage img = source.toImage().convertToFormat(QImage::Format_ARGB32);
    const int height = img.height();
    const int width = img.width();
    for (int y = 0; y < height; ++y)
    {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto *scanline = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < width; ++x)
        {
            const QRgb pixel = scanline[x];
            const int alpha = qAlpha(pixel);
            if (alpha == 0)
            {
                continue;
            }

            float r = static_cast<float>(qRed(pixel));
            float g = static_cast<float>(qGreen(pixel));
            float b = static_cast<float>(qBlue(pixel));

            if (cursed)
            {
                // CSS Filter Effects Level 1:
                // grayscale(1)    -> L = 0.2126*R + 0.7152*G + 0.0722*B
                // brightness(0.7) -> C2 = 0.7 * L
                // contrast(2.5)   -> C3 = clamp(2.5 * (C2 - 0.5) + 0.5, 0, 1)
                //                       = clamp(1.75 * L - 0.75, 0, 1)
                const float lum = (0.2126F * r) + (0.7152F * g) + (0.0722F * b);
                const float v =
                    std::clamp((1.75F * lum) - 191.25F, 0.0F, 255.0F);
                r = v;
                g = v;
                b = v;
            }

            if (party)
            {
                // CSS Filter Effects Level 1:
                // sepia(0.5) -> hue-rotate(angle) -> saturate(2.5)
                const float sr =
                    std::clamp((0.6965F * r) + (0.3845F * g) + (0.0945F * b),
                               0.0F, 255.0F);
                const float sg =
                    std::clamp((0.1745F * r) + (0.8430F * g) + (0.0840F * b),
                               0.0F, 255.0F);
                const float sb =
                    std::clamp((0.1360F * r) + (0.2670F * g) + (0.5655F * b),
                               0.0F, 255.0F);

                const float hr = std::clamp(
                    (h00 * sr) + (h01 * sg) + (h02 * sb), 0.0F, 255.0F);
                const float hg = std::clamp(
                    (h10 * sr) + (h11 * sg) + (h12 * sb), 0.0F, 255.0F);
                const float hb = std::clamp(
                    (h20 * sr) + (h21 * sg) + (h22 * sb), 0.0F, 255.0F);

                r = std::clamp((2.1805F * hr) - (1.0725F * hg) - (0.1080F * hb),
                               0.0F, 255.0F);
                g = std::clamp(
                    (-0.3195F * hr) + (1.4275F * hg) - (0.1080F * hb), 0.0F,
                    255.0F);
                b = std::clamp(
                    (-0.3195F * hr) - (1.0725F * hg) + (2.3920F * hb), 0.0F,
                    255.0F);
            }

            const int ri = static_cast<int>(r + 0.5F);
            const int gi = static_cast<int>(g + 0.5F);
            const int bi = static_cast<int>(b + 0.5F);
            scanline[x] = qRgba(ri, gi, bi, alpha);
        }
    }

    QPixmap result = QPixmap::fromImage(std::move(img));
    result.setDevicePixelRatio(source.devicePixelRatio());
    QPixmapCache::insert(cacheKey, result);
    return result;
}

bool applyEmoteEffectPainterState(QPainter &painter, const QRectF &fullRect,
                                  chatterino::EmoteEffectFlags effects,
                                  float scale, unsigned long posMs)
{
    const bool flipX = effects.has(chatterino::EmoteEffectFlag::FlipX);
    const bool flipY = effects.has(chatterino::EmoteEffectFlag::FlipY);
    const bool growX = effects.has(chatterino::EmoteEffectFlag::GrowX);
    const bool rotateLeft =
        effects.has(chatterino::EmoteEffectFlag::RotateLeft);
    const bool rotateRight =
        effects.has(chatterino::EmoteEffectFlag::RotateRight);
    const bool rotated = rotateLeft != rotateRight;
    const bool shake = effects.has(chatterino::EmoteEffectFlag::Shake);

    if (!flipX && !flipY && !growX && !rotated && !shake)
    {
        return false;
    }

    painter.save();
    if (growX || rotated)
    {
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
    }
    if (shake)
    {
        const auto step = (posMs % SHAKE_DURATION_MS) / SHAKE_STEP_MS;
        const auto &offset = SHAKE_OFFSETS.at(step);
        painter.translate(offset.x() * scale, offset.y() * scale);
    }
    if (rotated || flipX || flipY)
    {
        const auto center = fullRect.center();
        painter.translate(center.x(), center.y());
        if (rotated)
        {
            painter.rotate(rotateRight ? 90.0 : -90.0);
        }
        if (flipX || flipY)
        {
            painter.scale(flipX ? -1.0 : 1.0, flipY ? -1.0 : 1.0);
        }
        painter.translate(-center.x(), -center.y());
    }
    return true;
}

void drawLayeredPixmap(QPainter &painter, const QRectF &fullRect,
                       const QSizeF &size, const QPixmap &pixmap,
                       chatterino::EmoteEffectFlags effects, bool rotated,
                       bool hasPixelFilter, int hueBucket)
{
    QRectF destRect(0, 0, size.width(), size.height());
    if (rotated)
    {
        destRect.moveCenter(fullRect.center());
    }
    else
    {
        // Matching the web chat behavior, we center the emote within the overall
        // binding box. E.g. small overlay emotes like cvMask will sit in the direct
        // center of even wide emotes.
        alignRectBottomCenter(destRect, fullRect);
    }

    if (hasPixelFilter)
    {
        painter.drawPixmap(destRect,
                           applyEmotePixelFilters(pixmap, effects, hueBucket),
                           QRectF());
    }
    else
    {
        painter.drawPixmap(destRect, pixmap, QRectF());
    }
}

}  // namespace

namespace chatterino {

const QRectF &MessageLayoutElement::getRect() const
{
    return this->rect_;
}

MessageLayoutElement::MessageLayoutElement(MessageElement &creator, QSizeF size)
    : rect_(QPointF{}, size)
    , creator_(creator)
{
    DebugCount::increase(DebugObject::MessageLayoutElement);
}

MessageLayoutElement::~MessageLayoutElement()
{
    DebugCount::decrease(DebugObject::MessageLayoutElement);
}

MessageElement &MessageLayoutElement::getCreator() const
{
    return this->creator_;
}

void MessageLayoutElement::setPosition(QPointF point)
{
    this->rect_.moveTopLeft(point);
}

bool MessageLayoutElement::hasTrailingSpace() const
{
    return this->trailingSpace;
}

bool MessageLayoutElement::hasZeroLeadingSpace() const
{
    return false;
}

size_t MessageLayoutElement::getLine() const
{
    return this->line_;
}

void MessageLayoutElement::setLine(size_t line)
{
    this->line_ = line;
}

MessageLayoutElement *MessageLayoutElement::setTrailingSpace(bool value)
{
    this->trailingSpace = value;

    return this;
}

MessageLayoutElement *MessageLayoutElement::setLink(const Link &link)
{
    this->link_ = link;
    return this;
}

MessageLayoutElement *MessageLayoutElement::setText(const QString &_text)
{
    this->text_ = _text;
    return this;
}

Link MessageLayoutElement::getLink() const
{
    if (this->link_)
    {
        return *this->link_;
    }
    return this->creator_.getLink();
}

const QString &MessageLayoutElement::getText() const
{
    return this->text_;
}

FlagsEnum<MessageElementFlag> MessageLayoutElement::getFlags() const
{
    return this->creator_.getFlags();
}

int MessageLayoutElement::getWordId() const
{
    return this->wordId_;
}

void MessageLayoutElement::setWordId(int wordId)
{
    this->wordId_ = wordId;
}

//
// IMAGE
//

ImageLayoutElement::ImageLayoutElement(MessageElement &creator, ImagePtr image,
                                       QSizeF size)
    : MessageLayoutElement(creator, size)
    , image_(std::move(image))
{
    this->trailingSpace = creator.hasTrailingSpace();
}

void ImageLayoutElement::addCopyTextToString(QString &str, uint32_t from,
                                             uint32_t to) const
{
    const auto *emoteElement =
        dynamic_cast<EmoteElement *>(&this->getCreator());
    if (emoteElement)
    {
        str += emoteElement->getEmote()->getCopyString();
        str = TwitchEmotes::cleanUpEmoteCode(str);
        if (this->hasTrailingSpace() && to >= 2)
        {
            str += ' ';
        }
    }
    else if (const auto *imageElement =
                 dynamic_cast<ScalingImageElement *>(&this->getCreator()))
    {
        str += imageElement->copyText();
        if (!imageElement->copyText().isEmpty() && this->hasTrailingSpace() &&
            to >= 2)
        {
            str += ' ';
        }
    }
}

size_t ImageLayoutElement::getSelectionIndexCount() const
{
    return this->trailingSpace ? 2 : 1;
}

void ImageLayoutElement::paint(QPainter &painter,
                               const MessageColors & /*messageColors*/)
{
    if (this->image_ == nullptr)
    {
        return;
    }

    auto pixmap = this->image_->pixmapOrLoad();
    if (pixmap && !this->image_->animated())
    {
        // fourtf: make it use qreal values
        painter.drawPixmap(QRectF(this->getRect()), *pixmap, QRectF());
    }
}

bool ImageLayoutElement::paintAnimated(QPainter &painter, qreal yOffset)
{
    if (this->image_ == nullptr)
    {
        return false;
    }

    if (this->image_->animated())
    {
        if (auto pixmap = this->image_->pixmapOrLoad())
        {
            auto rect = this->getRect();
            rect.moveTop(rect.y() + yOffset);
            const bool smooth =
                this->getFlags().has(MessageElementFlag::TwitchGif);
            if (smooth)
            {
                painter.save();
                painter.setRenderHint(QPainter::SmoothPixmapTransform);
            }
            painter.drawPixmap(QRectF(rect), *pixmap, QRectF());
            if (smooth)
            {
                painter.restore();
            }
            return true;
        }
    }
    return false;
}

int ImageLayoutElement::getMouseOverIndex(QPointF abs) const
{
    if (abs.x() >= this->getRect().center().x())
    {
        return static_cast<int>(this->getSelectionIndexCount());
    }

    return 0;
}

qreal ImageLayoutElement::getXFromIndex(size_t index)
{
    if (index <= 0)
    {
        return this->getRect().left();
    }
    else if (index == 1)
    {
        // fourtf: remove space width
        return this->getRect().right();
    }
    else
    {
        return this->getRect().right();
    }
}

//
// LAYERED IMAGE
//

LayeredImageLayoutElement::LayeredImageLayoutElement(
    MessageElement &creator, std::vector<ImagePtr> images,
    std::vector<QSizeF> sizes, QSizeF largestSize, EmoteEffectFlags effects,
    float scale)
    : MessageLayoutElement(creator, largestSize)
    , images_(std::move(images))
    , sizes_(std::move(sizes))
    , effects_(effects)
    , scale_(scale)
{
    assert(this->images_.size() == this->sizes_.size());
    this->trailingSpace = creator.hasTrailingSpace();
}

bool LayeredImageLayoutElement::hasZeroLeadingSpace() const
{
    return this->effects_.has(EmoteEffectFlag::ZeroSpace);
}

void LayeredImageLayoutElement::addCopyTextToString(QString &str, uint32_t from,
                                                    uint32_t to) const
{
    const auto *layeredEmoteElement =
        dynamic_cast<LayeredEmoteElement *>(&this->getCreator());
    if (layeredEmoteElement)
    {
        // cleaning is taken care in call
        str += layeredEmoteElement->getCleanCopyString();
        if (this->hasTrailingSpace() && to >= 2)
        {
            str += ' ';
        }
    }
}

size_t LayeredImageLayoutElement::getSelectionIndexCount() const
{
    return this->trailingSpace ? 2 : 1;
}

void LayeredImageLayoutElement::paint(QPainter &painter,
                                      const MessageColors & /*messageColors*/)
{
    // Emotes with animated effects (Party, Shake) are rendered exclusively in
    // paintAnimated() so they never leave a static copy baked into the message buffer.
    if (this->effects_.hasAny(EmoteEffectFlag::Party, EmoteEffectFlag::Shake))
    {
        return;
    }

    auto fullRect = QRectF(this->getRect());

    const bool hasPixelFilter = this->effects_.has(EmoteEffectFlag::Cursed);
    const bool rotated = this->effects_.has(EmoteEffectFlag::RotateLeft) !=
                         this->effects_.has(EmoteEffectFlag::RotateRight);
    bool painterSaved = false;

    for (size_t i = 0; i < this->images_.size(); ++i)
    {
        auto &img = this->images_[i];
        if (img == nullptr)
        {
            continue;
        }

        auto pixmap = img->pixmapOrLoad();
        if (img->animated())
        {
            // As soon as we see an animated emote layer, we can stop rendering
            // the static emotes. The paintAnimated function will render any
            // static emotes layered on top of the first seen animated emote.
            break;
        }

        if (pixmap)
        {
            if (!painterSaved)
            {
                painterSaved = applyEmoteEffectPainterState(
                    painter, fullRect, this->effects_, this->scale_, 0);
            }

            drawLayeredPixmap(painter, fullRect, this->sizes_[i], *pixmap,
                              this->effects_, rotated, hasPixelFilter, 0);
        }
    }

    if (painterSaved)
    {
        painter.restore();
    }
}

bool LayeredImageLayoutElement::paintAnimated(QPainter &painter, qreal yOffset)
{
    auto fullRect = QRectF(this->getRect());
    fullRect.moveTop(fullRect.y() + yOffset);
    bool animatedFlag = false;

    const bool hasAnimatedEffect =
        this->effects_.hasAny(EmoteEffectFlag::Party, EmoteEffectFlag::Shake);
    const bool hasPixelFilter =
        this->effects_.hasAny(EmoteEffectFlag::Cursed, EmoteEffectFlag::Party);
    const bool rotated = this->effects_.has(EmoteEffectFlag::RotateLeft) !=
                         this->effects_.has(EmoteEffectFlag::RotateRight);
    const unsigned long posMs =
        hasAnimatedEffect ? getAnimationPositionMs() : 0UL;
    const int hueBucket =
        this->effects_.has(EmoteEffectFlag::Party)
            ? static_cast<int>(((posMs % PARTY_DURATION_MS) * PARTY_STEPS) /
                               PARTY_DURATION_MS)
            : 0;
    bool painterSaved = false;

    for (size_t i = 0; i < this->images_.size(); ++i)
    {
        auto &img = this->images_[i];
        if (img == nullptr)
        {
            continue;
        }

        // If we have a static emote layered on top of an animated emote, or an
        // animated effect on the stack, render all layers here.
        if (hasAnimatedEffect || img->animated() || animatedFlag)
        {
            if (auto pixmap = img->pixmapOrLoad())
            {
                if (!painterSaved)
                {
                    painterSaved = applyEmoteEffectPainterState(
                        painter, fullRect, this->effects_, this->scale_, posMs);
                }

                drawLayeredPixmap(painter, fullRect, this->sizes_[i], *pixmap,
                                  this->effects_, rotated, hasPixelFilter,
                                  hueBucket);
                animatedFlag = true;
            }
        }
    }

    if (painterSaved)
    {
        painter.restore();
    }

    return animatedFlag;
}

int LayeredImageLayoutElement::getMouseOverIndex(QPointF abs) const
{
    if (abs.x() >= this->getRect().center().x())
    {
        return static_cast<int>(this->getSelectionIndexCount());
    }

    return 0;
}

qreal LayeredImageLayoutElement::getXFromIndex(size_t index)
{
    if (index <= 0)
    {
        return this->getRect().left();
    }
    else if (index == 1)
    {
        // fourtf: remove space width
        return this->getRect().right();
    }
    else
    {
        return this->getRect().right();
    }
}

//
// IMAGE WITH BACKGROUND
//
ImageWithBackgroundLayoutElement::ImageWithBackgroundLayoutElement(
    MessageElement &creator, ImagePtr image, QSizeF size, QColor color)
    : ImageLayoutElement(creator, std::move(image), size)
    , color_(color)
{
}

void ImageWithBackgroundLayoutElement::paint(
    QPainter &painter, const MessageColors & /*messageColors*/)
{
    if (this->image_ == nullptr)
    {
        return;
    }

    auto pixmap = this->image_->pixmapOrLoad();
    if (pixmap && !this->image_->animated())
    {
        painter.fillRect(QRectF(this->getRect()), this->color_);

        // fourtf: make it use qreal values
        painter.drawPixmap(QRectF(this->getRect()), *pixmap, QRectF());
    }
}

//
// IMAGE WITH CIRCLE BACKGROUND
//
ImageWithCircleBackgroundLayoutElement::ImageWithCircleBackgroundLayoutElement(
    MessageElement &creator, ImagePtr image, const QSize &imageSize,
    QColor color, int padding)
    : ImageLayoutElement(creator, image,
                         imageSize + QSize(padding, padding) * 2)
    , color_(color)
    , imageSize_(imageSize)
    , padding_(padding)
{
}

void ImageWithCircleBackgroundLayoutElement::paint(
    QPainter &painter, const MessageColors & /*messageColors*/)
{
    if (this->image_ == nullptr)
    {
        return;
    }

    auto pixmap = this->image_->pixmapOrLoad();
    if (pixmap && !this->image_->animated())
    {
        QRectF boxRect(this->getRect());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QBrush(this->color_, Qt::SolidPattern));
        painter.drawEllipse(boxRect);

        QRectF imgRect;
        imgRect.setTopLeft(boxRect.topLeft());
        imgRect.setSize(this->imageSize_);
        imgRect.translate(this->padding_, this->padding_);

        painter.drawPixmap(imgRect, *pixmap, QRectF());
    }
}

//
// TEXT
//

TextLayoutElement::TextLayoutElement(MessageElement &_creator, QString &_text,
                                     QSizeF size, QColor _color,
                                     FontStyle _style,
                                     MessageColor::Type messageColor,
                                     float _scale, float dpr)
    : MessageLayoutElement(_creator, size)
    , color_(_color)
    , style_(_style)
    , messageColor_(messageColor)
    , scale_(_scale)
    , dpr_(dpr)
{
    this->setText(_text);
}

void TextLayoutElement::addCopyTextToString(QString &str, uint32_t from,
                                            uint32_t to) const
{
    str += this->getText().mid(from, to - from);

    if (this->hasTrailingSpace() && to > this->getText().length())
    {
        str += ' ';
    }
}

size_t TextLayoutElement::getSelectionIndexCount() const
{
    return this->getText().length() + (this->trailingSpace ? 1 : 0);
}

void TextLayoutElement::paint(QPainter &painter,
                              const MessageColors & /*messageColors*/)
{
    auto *app = getApp();
    QString text = this->getText();
    if (text.isRightToLeft() || this->reversedNeutral)
    {
        text.prepend(RTL_EMBED);
    }

    auto font = app->getFonts()->getFont(this->style_, this->scale_);
    auto metrics = app->getFonts()->getFontMetrics(this->style_, this->scale_);

    bool isNametag = this->getLink().type == chatterino::Link::UserInfo ||
                     this->getLink().type == chatterino::Link::UserWhisper;
    bool drawPaint = isNametag && this->messageColor_ != MessageColor::System &&
                     getSettings()->displaySevenTVPaints;
    if (drawPaint)
    {
        auto paint = app->getSeventvPaints()->getPaint(
            this->getLink().value.toLower(),
            this->getCreator().getFlags().has(
                MessageElementFlag::KickUsername));
        if (paint)
        {
            if (paint->animated())
            {
                return;
            }

            auto paintPixmap = paint->getPixmap(
                this->getText(), font, this->color_, this->getRect().size(),
                this->scale_, this->dpr_);

            painter.drawPixmap(this->getRect().topLeft(), paintPixmap);
            return;
        }
    }

    painter.setPen(this->color_);
    painter.setFont(font);

    QPointF pivot(this->getRect().x(), this->getRect().y() + metrics.ascent());
    painter.drawText(pivot, text);
}

bool TextLayoutElement::paintAnimated(QPainter &painter, const qreal yOffset)
{
    if (this->getRect().isEmpty())
    {
        return false;
    }

    const auto font = getApp()->getFonts()->getFont(this->style_, this->scale_);

    const bool isNametag =
        this->getLink().type == chatterino::Link::UserInfo ||
        this->getLink().type == chatterino::Link::UserWhisper;
    const bool drawPaint = isNametag && getSettings()->displaySevenTVPaints;
    if (!drawPaint)
    {
        return false;
    }
    const auto paint = getApp()->getSeventvPaints()->getPaint(
        this->getLink().value.toLower(),
        this->getCreator().getFlags().has(MessageElementFlag::KickUsername));
    if (!paint || !paint->animated())
    {
        return false;
    }

    const auto paintPixmap =
        paint->getPixmap(this->getText(), font, this->color_,
                         this->getRect().size(), this->scale_, this->dpr_);

    auto rect = this->getRect();
    rect.moveTop(rect.y() + yOffset);
    painter.drawPixmap(rect, paintPixmap, QRectF());
    return true;
}

int TextLayoutElement::getMouseOverIndex(QPointF abs) const
{
    if (abs.x() < this->getRect().left())
    {
        return 0;
    }

    auto *app = getApp();

    auto metrics = app->getFonts()->getFontMetrics(this->style_, this->scale_);
    auto x = this->getRect().left();

    for (auto i = 0; i < this->getText().size(); i++)
    {
        auto &&text = this->getText();
        auto width = metrics.horizontalAdvance(this->getText()[i]);

        // accept mouse to be at only 50%+ of character width to increase index
        if (x + (width * 0.5) > abs.x())
        {
            if (text.size() > i + 1 &&
                QChar::isLowSurrogate(static_cast<char32_t>(text[i].unicode())))
            {
                i++;
            }

            return i;
        }

        x += width;
    }

    //    if (this->hasTrailingSpace() && abs.x() < this->getRect().right())
    //    {
    //        return this->getSelectionIndexCount() - 1;
    //    }

    return this->getSelectionIndexCount() - (this->hasTrailingSpace() ? 1 : 0);
}

qreal TextLayoutElement::getXFromIndex(size_t index)
{
    auto *app = getApp();

    auto metrics = app->getFonts()->getFontMetrics(this->style_, this->scale_);

    if (index <= 0)
    {
        return this->getRect().left();
    }
    else if (index < static_cast<size_t>(this->getText().size()))
    {
        qreal x = 0;
        for (size_t i = 0; i < index; i++)
        {
            x += metrics.horizontalAdvance(
                this->getText()[static_cast<QString::size_type>(i)]);
        }
        return x + this->getRect().left();
    }
    else
    {
        return this->getRect().right();
    }
}

// TEXT ICON
TextIconLayoutElement::TextIconLayoutElement(MessageElement &creator,
                                             const QString &_line1,
                                             const QString &_line2,
                                             float _scale, QSizeF size)
    : MessageLayoutElement(creator, size)
    , scale(_scale)
    , line1(_line1)
    , line2(_line2)
{
}

void TextIconLayoutElement::addCopyTextToString(QString &str, uint32_t from,
                                                uint32_t to) const
{
}

size_t TextIconLayoutElement::getSelectionIndexCount() const
{
    return this->trailingSpace ? 2 : 1;
}

void TextIconLayoutElement::paint(QPainter &painter,
                                  const MessageColors &messageColors)
{
    auto *app = getApp();

    QFont font = app->getFonts()->getFont(FontStyle::Tiny, this->scale);

    painter.setPen(messageColors.systemText);
    painter.setFont(font);

    QTextOption option;
    option.setAlignment(Qt::AlignHCenter);

    if (this->line2.isEmpty())
    {
        painter.drawText(this->getRect(), this->line1, option);
    }
    else
    {
        painter.drawText(
            QPointF{
                this->getRect().x(),
                this->getRect().y() + (this->getRect().height() / 2),
            },
            this->line1);
        painter.drawText(
            QPointF{
                this->getRect().x(),
                this->getRect().y() + this->getRect().height(),
            },
            this->line2);
    }
}

bool TextIconLayoutElement::paintAnimated(QPainter & /*painter*/,
                                          qreal /*yOffset*/)
{
    return false;
}

int TextIconLayoutElement::getMouseOverIndex(QPointF abs) const
{
    if (abs.x() >= this->getRect().center().x())
    {
        return static_cast<int>(this->getSelectionIndexCount());
    }

    return 0;
}

qreal TextIconLayoutElement::getXFromIndex(size_t index)
{
    if (index <= 0)
    {
        return this->getRect().left();
    }
    else if (index == 1)
    {
        // fourtf: remove space width
        return this->getRect().right();
    }
    else
    {
        return this->getRect().right();
    }
}

ReplyCurveLayoutElement::ReplyCurveLayoutElement(MessageElement &creator,
                                                 qreal width, float thickness,
                                                 float radius,
                                                 float neededMargin)
    : MessageLayoutElement(creator, QSizeF(width, 0))
    , pen_(QColor("#888"), thickness, Qt::SolidLine, Qt::RoundCap)
    , radius_(radius)
    , neededMargin_(neededMargin)
{
}

void ReplyCurveLayoutElement::paint(QPainter &painter,
                                    const MessageColors & /*messageColors*/)
{
    QRectF paintRect(this->getRect());
    QPainterPath path;

    QRectF curveRect = paintRect.marginsRemoved(QMarginsF(
        this->neededMargin_, this->neededMargin_, 0, this->neededMargin_));

    // Make sure that our curveRect can always fit the radius curve
    if (curveRect.height() < this->radius_)
    {
        curveRect.setTop(curveRect.top() -
                         (this->radius_ - curveRect.height()));
    }

    QPointF bStartPoint(curveRect.left(), curveRect.top() + this->radius_);
    QPointF bEndPoint(curveRect.left() + this->radius_, curveRect.top());
    QPointF bControlPoint(curveRect.topLeft());

    // Draw line from bottom left to curve
    path.moveTo(curveRect.bottomLeft());
    path.lineTo(bStartPoint);

    // Draw curve path
    path.quadTo(bControlPoint, bEndPoint);

    // Draw line from curve to top right
    path.lineTo(curveRect.topRight());

    // Render curve
    painter.setPen(this->pen_);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.drawPath(path);
}

bool ReplyCurveLayoutElement::paintAnimated(QPainter & /*painter*/,
                                            qreal /*yOffset*/)
{
    return false;
}

int ReplyCurveLayoutElement::getMouseOverIndex(QPointF abs) const
{
    if (abs.x() >= this->getRect().center().x())
    {
        return static_cast<int>(this->getSelectionIndexCount());
    }

    return 0;
}

qreal ReplyCurveLayoutElement::getXFromIndex(size_t index)
{
    if (index <= 0)
    {
        return this->getRect().left();
    }

    return this->getRect().right();
}

void ReplyCurveLayoutElement::addCopyTextToString(QString &str, uint32_t from,
                                                  uint32_t to) const
{
}

size_t ReplyCurveLayoutElement::getSelectionIndexCount() const
{
    return 1;
}

}  // namespace chatterino
