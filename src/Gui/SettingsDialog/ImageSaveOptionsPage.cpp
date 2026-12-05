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
#include <QListView>
#include <QMimeDatabase>
#include <QStandardItemModel>
#include <QStyledItemDelegate>

using namespace Qt::StringLiterals;

enum ImageFormatRoles {
    FormatRole = Qt::UserRole, // Same role as QComboBox::itemData
    FormatsForMimeTypeRole,
    QMimeTypeRole,
    FormatDescription,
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

class FormatDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit FormatDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        option->text = option->text % u':' % QChar::LineSeparator % displayText(index.data(FormatDescription), option->locale);
    }
};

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
                if (item->isEnabled()) {
                    m_ui->kcfg_preferredImageFormat->setCurrentIndex(i);
                }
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
        QMimeDatabase mimeDb;
        auto pushItem = [&](QByteArray mimetype, QString displayText, QString formatDescription) {
            const auto formats = [&] {
                const auto baList = QImageWriter::imageFormatsForMimeType(mimetype);
                QStringList list;
                list.reserve(baList.size());
                for (const auto &ba : baList) {
                    list.emplace_back(QString::fromUtf8(ba));
                }
                return list;
            }();
            const auto qMimeType = mimeDb.mimeTypeForName(QString::fromUtf8(mimetype));
            const auto item = items.emplace_back(new QStandardItem());
            item->setEnabled(!formats.empty());
            item->setText(displayText);
            item->setAccessibleDescription(qMimeType.comment());
            item->setData(QVariant::fromValue(formats.value(0)), FormatRole);
            item->setData(QVariant::fromValue(formats), FormatsForMimeTypeRole);
            item->setData(QVariant::fromValue(qMimeType), QMimeTypeRole);
            item->setData(QVariant::fromValue(formatDescription), FormatDescription);
        };
        // provided by qtbase
        pushItem("image/png", u"PNG"_s, i18nc("@info concise image format description", "Lossless, the most compatible, SDR"));
        pushItem("image/jpeg", u"JPEG"_s, i18nc("@info concise image format description", "Lossy, very compatible, SDR"));
        // provided by qtimageformats
        pushItem("image/webp", u"WebP"_s, i18nc("@info concise image format description", "Lossy & lossless, compatible, SDR"));
        // provided by kimageformats
        pushItem("image/avif", u"AVIF"_s, i18nc("@info concise image format description", "Lossy & lossless, SDR & HDR"));
        pushItem("image/jxl", u"JXL"_s, i18nc("@info concise image format description", "Lossy & lossless, SDR & HDR"));
        model->invisibleRootItem()->insertRows(0, items);
        if (auto i = m_ui->kcfg_preferredImageFormat->findData(Settings::preferredImageFormat(), Qt::MatchExactly); i == -1) {
            const auto count = model->rowCount();
            for (i = 0; i < count; ++i) {
                auto item = model->item(i);
                if (!item->isEnabled()) {
                    continue;
                }
                const auto formats = item->data(FormatsForMimeTypeRole).toStringList();
                if (formats.contains(Settings::preferredImageFormat(), Qt::CaseInsensitive)) {
                    m_ui->kcfg_preferredImageFormat->setCurrentIndex(i);
                    break;
                }
            }
            if (i <= 0 || i == count) {
                // Reset to default if the user uninstalled a preferred image format handler.
                i = m_ui->kcfg_preferredImageFormat->findData(Settings::defaultPreferredImageFormatValue());
                m_ui->kcfg_preferredImageFormat->setCurrentIndex(std::max(0, i));
            }
        }
        // Default QComboBox view is a QListView subclass
        const auto view = qobject_cast<QListView *>(m_ui->kcfg_preferredImageFormat->view());
        m_ui->kcfg_preferredImageFormat->setItemDelegate(new FormatDelegate(view));
        view->setMinimumSize(view->sizeHint());
        view->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);
    }
    connect(m_ui->kcfg_preferredImageFormat, &QComboBox::currentTextChanged, this, &ImageSaveOptionsPage::updateFilenamePreview);
    connect(m_ui->kcfg_preferredImageFormat, &QComboBox::currentTextChanged, this, &ImageSaveOptionsPage::updateImageCompressionQualityEnabled);
    updateImageCompressionQualityEnabled();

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

#include "ImageSaveOptionsPage.moc"
