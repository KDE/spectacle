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
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

enum ImageFormatRoles {
    FormatRole = Qt::UserRole, // Same role as QComboBox::itemData
    FormatsForMimeTypeRole,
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

class FormatItemWidget : public QWidget
{
    Q_OBJECT
public:
    explicit FormatItemWidget(const QModelIndex &index, QComboBox *comboBox)
        : QWidget(comboBox->view()->viewport())
        , m_index(index)
        , m_comboBox(comboBox)
        , m_title(new QLabel(this))
        , m_subTitle(new QLabel(this))
    {
        setFocusPolicy(Qt::NoFocus);
        setMouseTracking(true); // needed to keep menu item hover events working
        m_title->setFocusPolicy(Qt::NoFocus);
        m_title->setForegroundRole(QPalette::Text);
        m_subTitle->setFocusPolicy(Qt::NoFocus);
        m_subTitle->setForegroundRole(QPalette::Text);
        m_subTitle->setFont(QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
        auto layout = new QVBoxLayout(this);
        layout->setSpacing(0); // spaced like two lines are one text block
        layout->addWidget(m_title, 0, Qt::AlignLeft | Qt::AlignVCenter);
        layout->addWidget(m_subTitle, 0, Qt::AlignLeft | Qt::AlignVCenter);
    }

    QLabel *title() const
    {
        return m_title;
    }

    QLabel *subTitle() const
    {
        return m_subTitle;
    }

    const QPersistentModelIndex &index() const
    {
        return m_index;
    }

protected:
    void resizeEvent(QResizeEvent *e) override
    {
        if (m_index.isValid()) {
            m_comboBox->model()->setData(m_index, sizeHint(), Qt::SizeHintRole);
        }
        QWidget::resizeEvent(e);
    }
private:
    QPersistentModelIndex m_index;
    QComboBox *m_comboBox;
    QLabel *m_title;
    QLabel *m_subTitle;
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

    { // Set up preferred image format combobox.
        const auto comboBox = m_ui->kcfg_preferredImageFormat;
        // Default QComboBox popup view is a QListView subclass.
        const auto view = qobject_cast<QListView *>(comboBox->view());
        // Default QComboBox model is a QStandardItemModel.
        const auto model = qobject_cast<QStandardItemModel *>(comboBox->model());
        // Combobox items are children of the root item.
        const auto modelRoot = model->invisibleRootItem();
        QMimeDatabase mimeDb;
        auto pushItem = [&](QLatin1String mimetype, QString text, QString description) {
            const auto formats = [&] {
                const auto baList = QImageWriter::imageFormatsForMimeType(mimetype.toUtf8());
                QStringList list;
                list.reserve(baList.size());
                for (const auto &ba : baList) {
                    list.emplace_back(QString::fromUtf8(ba));
                }
                return list;
            }();
            const auto qMimeType = mimeDb.mimeTypeForName(mimetype);
            QList items{new QStandardItem(), new QStandardItem()};
            items[0]->setEnabled(!formats.empty());
            items[0]->setText(text);
            items[0]->setToolTip(description);
            items[0]->setAccessibleText(text);
            items[0]->setAccessibleDescription(description);
            items[0]->setData(QVariant::fromValue(formats.value(0)), FormatRole);
            items[0]->setData(QVariant::fromValue(formats), FormatsForMimeTypeRole);
            items[0]->setData(QVariant::fromValue(qMimeType), QMimeTypeRole);
            items[1]->setEnabled(items[0]->isEnabled());
            modelRoot->insertRow(modelRoot->rowCount(), items);
            auto widget = new FormatItemWidget(items[1]->index(), comboBox);
            widget->setEnabled(items[1]->isEnabled());
            auto formatLabel = widget->title();
            auto descriptionLabel = widget->subTitle();
            formatLabel->setText(text);
            descriptionLabel->setText(description);
            view->setIndexWidget(widget->index(), widget);
        };
        // provided by qtbase
        pushItem("image/png"_L1, //
                 "PNG"_L1,
                 i18nc("@info concise PNG format description", //
                       "Lossless, high compatibility"));
        pushItem("image/jpeg"_L1, //
                 "JPEG"_L1,
                 i18nc("@info concise JPEG format description", //
                       "Lossy, high compatibility"));
        // provided by qtimageformats
        pushItem("image/webp"_L1, //
                 "WebP"_L1,
                 i18nc("@info concise WebP format description", //
                       "Lossy or lossless, fair compatibility"));
        // provided by kimageformats
        pushItem("image/avif"_L1, //
                 "AVIF"_L1,
                 i18nc("@info concise AVIF format description", //
                       "Lossy or lossless, low compatibility"));
        pushItem("image/jxl"_L1, //
                 "JXL"_L1,
                 i18nc("@info concise JXL format description", //
                       "Lossy or lossless, low compatibility"));
        if (auto i = comboBox->findData(Settings::preferredImageFormat(), Qt::MatchExactly); i == -1) {
            const auto count = model->rowCount();
            for (i = 0; i < count; ++i) {
                auto item = model->item(i);
                if (!item->isEnabled()) {
                    continue;
                }
                const auto formats = item->data(FormatsForMimeTypeRole).toStringList();
                if (formats.contains(Settings::preferredImageFormat(), Qt::CaseInsensitive)) {
                    comboBox->setCurrentIndex(i);
                    break;
                }
            }
            if (i <= 0 || i == count) {
                // Reset to default if the user uninstalled a preferred image format handler.
                i = comboBox->findData(Settings::defaultPreferredImageFormatValue());
                comboBox->setCurrentIndex(std::max(0, i));
            }
        }
        view->setModelColumn(1); // Combobox uses column 0, popup uses column 1
        // Allow popup to be wider than the combobox.
        view->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);
        view->setSizeAdjustPolicy(QAbstractItemView::AdjustToContents);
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
