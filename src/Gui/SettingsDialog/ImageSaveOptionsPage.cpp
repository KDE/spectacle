/*
 *  SPDX-FileCopyrightText: 2019 David Redondo <kde@david-redondo.de>
 *  SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ImageSaveOptionsPage.h"

#include "ExportManager.h"
#include "SaveOptionsUtils.h"
#include "ui_ImageSaveOptions.h"

#include <KLocalizedString>

#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QFontDatabase>
#include <QImageIOHandler>
#include <QImageWriter>
#include <QLabel>
#include <QLineEdit>
#include <QMimeDatabase>
#include <QStandardItemModel>

using namespace Qt::StringLiterals;

enum ImageFormatRoles {
    FormatsRole = Qt::UserRole, // Same role as QComboBox::itemData
    QMimeTypeRole,
};

static QStringList getFormatsWithoutQuality()
{
    static QStringList formatsWithoutQuality;
    if (!formatsWithoutQuality.empty()) {
        return formatsWithoutQuality;
    }

    formatsWithoutQuality.push_back(u"PNG"_s);
    formatsWithoutQuality.push_back(u"EXR"_s);

    const auto formats = QImageWriter::supportedImageFormats();
    QBuffer buffer;
    buffer.open(QBuffer::ReadWrite);
    QImageWriter writer(&buffer, "");
    for (const auto &format : formats) {
        writer.setDevice(&buffer);
        writer.setFormat(format);
        if (!writer.supportsOption(QImageIOHandler::Quality)) {
            formatsWithoutQuality.push_back(QString::fromLatin1(format));
        }
    }

    return formatsWithoutQuality;
}

ImageSaveOptionsPage::ImageSaveOptionsPage(QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui_ImageSaveOptions)
{
    m_ui->setupUi(this);

    m_ui->imageCompressionQualityHelpLable->setFont(QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
    const int sliderSpinboxHeightDiff = m_ui->qualitySpinner->sizeHint().height() - m_ui->kcfg_imageCompressionQuality->sizeHint().height();
    const int smallLabelLineEditHeightDiff =
        m_ui->kcfg_imageFilenameTemplate->sizeHint().height() - m_ui->imageCompressionQualityHelpLable->sizeHint().height();
    m_ui->qualityVLayout->setContentsMargins({
        0,
        std::max(0, qRound(sliderSpinboxHeightDiff / 2.0)),
        0,
        std::max(0, qRound(smallLabelLineEditHeightDiff / 2.0)),
    });

    connect(m_ui->kcfg_imageFilenameTemplate, &QLineEdit::textEdited, this, [&](const QString &newText) {
        const auto lastDot = newText.lastIndexOf(u'.');
        if (lastDot == -1 || lastDot == newText.size() -1) {
            return;
        }
        const auto model = qobject_cast<QStandardItemModel *>(m_ui->kcfg_preferredImageFormat->model());
        const auto count = model->rowCount();
        for (auto i = 0; i < count; ++i) {
            auto item = model->item(i);
            const auto qMimeType = item->data(QMimeTypeRole).value<QMimeType>();
            const auto suffixes = qMimeType.suffixes();
            const auto it = std::ranges::find_if(suffixes, [&](const QString &suffix) {
                return newText.endsWith(u'.' % suffix, Qt::CaseInsensitive);
            });
            if (it != suffixes.end()) {
                m_ui->kcfg_imageFilenameTemplate->setText(newText.chopped(it->size() + 1));
                m_ui->kcfg_preferredImageFormat->setCurrentIndex(i);
                break;
            }
        }
    });
    connect(m_ui->kcfg_imageFilenameTemplate, &QLineEdit::textChanged, this, &ImageSaveOptionsPage::updateFilenamePreview);

    m_ui->preview->setFixedHeight(m_ui->kcfg_imageFilenameTemplate->height());

    {
        // Default QComboBox model is a QStandardItemModel
        const auto model = qobject_cast<QStandardItemModel *>(m_ui->kcfg_preferredImageFormat->model());
        QList<QStandardItem *> items;
        const auto supportedMimeTypes = QImageWriter::supportedMimeTypes();
        QMimeDatabase mimeDb;
        for (const auto &mimeType : supportedMimeTypes) {
            const auto qMimeType = mimeDb.mimeTypeForName(QString::fromUtf8(mimeType));
            if (!qMimeType.isValid()) { // Only valid mimetypes
                continue;
            }
            const auto formats = [&] {
                const auto baList = QImageWriter::imageFormatsForMimeType(mimeType);
                QStringList list;
                list.reserve(baList.size());
                for (const auto &ba : baList) {
                    list.emplace_back(QString::fromUtf8(ba));
                }
                return list;
            }();
            // Prefer formats that contain the name from the comment
            const auto comment = qMimeType.comment();
            const auto formatIt = std::ranges::find_if(formats, [&](const QString &format) {
                return comment.contains(format, Qt::CaseInsensitive);
            });
            const auto formatText = (formatIt != formats.end() ? *formatIt : formats[0]).toUpper();
            // Avoid duplicate formats.
            // Sometimes two different mimetypes can be effectively the same.
            // Example: image/vnd.ms-dds vs image/x-dds
            const auto existingIt = std::ranges::find_if(items, [&](QStandardItem *item) {
                return item->text() == formatText;
            });
            if (existingIt != items.end()) {
                continue;
            }
            auto item = new QStandardItem();
            item->setText(formatText);
            item->setData(formats, FormatsRole);
            item->setData(QVariant::fromValue(qMimeType), QMimeTypeRole);
            item->setToolTip(comment);
            item->setAccessibleDescription(comment);
            items.append(item);
        }
        model->invisibleRootItem()->insertRows(0, items);
        model->sort(0);
    }
    connect(m_ui->kcfg_preferredImageFormat, &QComboBox::currentTextChanged, this, &ImageSaveOptionsPage::updateFilenamePreview);
    connect(m_ui->kcfg_preferredImageFormat, &QComboBox::currentTextChanged, this, &ImageSaveOptionsPage::updateImageCompressionQualityEnabled);
    updateImageCompressionQualityEnabled();
    if (auto i = m_ui->kcfg_preferredImageFormat->findText(Settings::preferredImageFormat()); i == -1) {
        const auto model = qobject_cast<QStandardItemModel *>(m_ui->kcfg_preferredImageFormat->model());
        const auto count = model->rowCount();
        for (i = 0; i < count; ++i) {
            auto item = model->item(i);
            const auto formats = item->data(FormatsRole).toStringList();
            if (formats.contains(Settings::preferredImageFormat(), Qt::CaseInsensitive)) {
                m_ui->kcfg_preferredImageFormat->setCurrentIndex(i);
                break;
            }
        }
        if (i <= 0 || i == count) {
            // Reset to default if the user uninstalled a preferred image format handler.
            m_ui->kcfg_preferredImageFormat->setCurrentText(Settings::defaultPreferredImageFormatValue());
        }
    }

    m_ui->captureInstructionLabel->setText(CaptureInstructions::text(false));
    connect(m_ui->captureInstructionLabel, &QLabel::linkActivated, this, [this](const QString &link) {
        if (link == u"showmore"_s) {
            m_ui->captureInstructionLabel->setText(CaptureInstructions::text(true));
        } else if (link == u"showfewer"_s) {
            m_ui->captureInstructionLabel->setText(CaptureInstructions::text(false));
        } else {
            m_ui->kcfg_imageFilenameTemplate->insert(link);
        }
    });
}

ImageSaveOptionsPage::~ImageSaveOptionsPage() = default;

void ImageSaveOptionsPage::updateFilenamePreview()
{
    const auto qMimeType = m_ui->kcfg_preferredImageFormat->currentData(QMimeTypeRole).value<QMimeType>();
    const auto templateBasename = m_ui->kcfg_imageFilenameTemplate->text();
    ::updateFilenamePreview(m_ui->preview, templateBasename + u'.' + qMimeType.preferredSuffix(), Settings::imageSaveLocation());
}

void ImageSaveOptionsPage::updateImageCompressionQualityEnabled()
{
    const auto formatsWithoutQuality = getFormatsWithoutQuality();
    const bool enabled = !formatsWithoutQuality.contains(m_ui->kcfg_preferredImageFormat->currentText(), Qt::CaseInsensitive);

    m_ui->qualityLabel->setEnabled(enabled);
    m_ui->kcfg_imageCompressionQuality->setEnabled(enabled);
    m_ui->qualitySpinner->setEnabled(enabled);
    m_ui->imageCompressionQualityHelpLable->setEnabled(enabled);
}

#include "moc_ImageSaveOptionsPage.cpp"
