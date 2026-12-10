#include "ReviewDialogs.h"
#include "QtOwnership.h"
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include "UiUtils.h"
#include "config.h"
#include "exceptions/exceptions.h"

namespace {
    QString ratingCaption(int rating) {
        switch (rating) {
        case 1: return QString::fromUtf8("Ужасно");
        case 2: return QString::fromUtf8("Плохо");
        case 3: return QString::fromUtf8("Нормально");
        case 4: return QString::fromUtf8("Хорошо");
        case 5: return QString::fromUtf8("Отлично");
        default: return QString::fromUtf8("Выберите оценку от 1 до 5");
        }
    }
}

ReviewDialog::ReviewDialog(AppContext* contextValue, const std::shared_ptr<Appointment>& appointmentValue,
    QWidget* parent)
    : QDialog(parent), context(contextValue), appointment(appointmentValue), starButtons{},
    ratingHint(makeLabel(QString(), "ratingHint")), counterLabel(makeLabel(QString(), "mutedSmall")),
    commentEdit(makeQt<QPlainTextEdit>()) {
    setWindowTitle(QString::fromUtf8("Оценка визита"));
    setMinimumWidth(480);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(26, 24, 26, 22);
    root->setSpacing(14);
    root->addWidget(makeLabel(QString::fromUtf8("Оцените визит"), "loginTitle"));

    QLabel* info = makeLabel(QString::fromUtf8("%1 · %2\nМастер: %3")
        .arg(qs(appointment->getService()->getName()), formatDayTime(appointment->getStart()),
            qs(appointment->getMaster()->getName())), "muted");
    info->setWordWrap(true);
    root->addWidget(info);

    auto* stars = makeQt<QHBoxLayout>();
    stars->setSpacing(2);
    for (int i = 0; i < MAX_REVIEW_RATING; ++i) {
        QPushButton* star = makeQt<QPushButton>(QString::fromUtf8("★"));
        star->setObjectName("starButton");
        star->setCursor(Qt::PointingHandCursor);
        star->setFocusPolicy(Qt::NoFocus);
        star->setProperty("lit", false);
        connect(star, &QPushButton::clicked, this, [this, i]() { setRating(i + 1); });
        starButtons[static_cast<std::size_t>(i)] = star;
        stars->addWidget(star);
    }
    stars->addStretch(1);
    root->addLayout(stars);
    ratingHint->setText(ratingCaption(0));
    root->addWidget(ratingHint);

    root->addWidget(makeLabel(QString::fromUtf8("КОММЕНТАРИЙ (НЕОБЯЗАТЕЛЬНО)"), "fieldLabel"));
    commentEdit->setPlaceholderText(QString::fromUtf8("Расскажите, что понравилось или что можно улучшить"));
    commentEdit->setFixedHeight(110);
    root->addWidget(commentEdit);
    counterLabel->setAlignment(Qt::AlignRight);
    root->addWidget(counterLabel);
    root->addStretch(1);

    auto* buttons = makeQt<QDialogButtonBox>();
    okButton = makeButton(QString::fromUtf8("Отправить отзыв"), "primary");
    okButton->setEnabled(false);
    QPushButton* cancel = makeButton(QString::fromUtf8("Отмена"), "ghost");
    buttons->addButton(okButton, QDialogButtonBox::AcceptRole);
    buttons->addButton(cancel, QDialogButtonBox::RejectRole);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(commentEdit, &QPlainTextEdit::textChanged, this, &ReviewDialog::onCommentChanged);
    onCommentChanged();
}

void ReviewDialog::setRating(int value) {
    rating = value;
    for (int i = 0; i < MAX_REVIEW_RATING; ++i) {
        QPushButton* star = starButtons[static_cast<std::size_t>(i)];
        star->setProperty("lit", i < rating);
        repolish(star);
    }
    ratingHint->setText(ratingCaption(rating));
    okButton->setEnabled(rating > 0);
}

void ReviewDialog::onCommentChanged() {
    const QString text = commentEdit->toPlainText();
    counterLabel->setText(QString("%1 / %2").arg(text.size()).arg(MAX_REVIEW_CHARS));
    if (text.size() > MAX_REVIEW_CHARS) {
        QString shortened = text.left(MAX_REVIEW_CHARS);
        commentEdit->setPlainText(shortened);
        QTextCursor cursor = commentEdit->textCursor();
        cursor.movePosition(QTextCursor::End);
        commentEdit->setTextCursor(cursor);
    }
}

void ReviewDialog::accept() {
    Barbershop& shop = context->shop();
    try {
        if (rating < MIN_REVIEW_RATING) return;
        QString comment = commentEdit->toPlainText().simplified();
        comment.replace('|', '/');
        if (!askConfirm(this, QString::fromUtf8("Отправить отзыв"),
            QString::fromUtf8("Оценка %1 из %2 для мастера «%3». Изменить отзыв после отправки нельзя, "
                "удалить его может только администратор.")
                .arg(rating).arg(MAX_REVIEW_RATING).arg(qs(appointment->getMaster()->getName())),
            QString::fromUtf8("Да, отправить"))) {
            return;
        }
        shop.addReview(appointment, rating, ss(comment), context->user());
        showSuccess(this, QString::fromUtf8("Спасибо за отзыв"),
            QString::fromUtf8("Ваша оценка учтена в рейтинге мастера."));
        QDialog::accept();
    }
    catch (const InvalidDataException&) {
        showError(this, shop);
    }
    catch (const std::exception&) {
        showError(this, shop);
        QDialog::reject();
    }
}

ReviewListDialog::ReviewListDialog(AppContext* contextValue, const std::shared_ptr<Master>& masterValue,
    QWidget* parent)
    : QDialog(parent), context(contextValue), master(masterValue),
    summaryLabel(makeLabel(QString(), "muted")) {
    setWindowTitle(QString::fromUtf8("Отзывы о мастере"));
    setMinimumSize(560, 520);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(26, 24, 26, 22);
    root->setSpacing(12);
    root->addWidget(makeLabel(QString::fromUtf8("Отзывы · %1").arg(qs(master->getName())), "loginTitle"));
    root->addWidget(summaryLabel);

    auto* scroll = makeQt<QScrollArea>();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* inner = makeQt<QWidget>();
    scroll->setWidget(inner);
    listLayout = new QVBoxLayout(inner);
    listLayout->setContentsMargins(0, 0, 8, 0);
    listLayout->setSpacing(10);
    root->addWidget(scroll, 1);

    auto* buttons = makeQt<QDialogButtonBox>();
    QPushButton* close = makeButton(QString::fromUtf8("Закрыть"), "ghost");
    buttons->addButton(close, QDialogButtonBox::RejectRole);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    fillList();
}

bool ReviewListDialog::hasChanges() const { return changed; }

void ReviewListDialog::fillList() {
    const Barbershop& shop = context->shop();
    summaryLabel->setText(ratingSummary(shop, *master));
    clearLayout(listLayout);
    const std::vector<std::shared_ptr<Review>> reviews = shop.getMasterReviews(*master);
    if (reviews.empty()) {
        listLayout->addWidget(makeLabel(QString::fromUtf8("Отзывов пока нет. Они появятся после оценки визитов клиентами."),
            "emptyState"));
    }
    for (const auto& review : reviews) {
        QPushButton* remove = nullptr;
        QFrame* card = makeReviewCard(review, context->isAdmin() ? &remove : nullptr);
        if (remove != nullptr) {
            connect(remove, &QPushButton::clicked, this, [this, review]() { removeReview(review); });
        }
        listLayout->addWidget(card);
    }
    listLayout->addStretch(1);
}

void ReviewListDialog::removeReview(const std::shared_ptr<Review>& review) {
    Barbershop& shop = context->shop();
    try {
        if (!askConfirm(this, QString::fromUtf8("Удаление отзыва"),
            QString::fromUtf8("Удалить отзыв клиента «%1»? Рейтинг мастера будет пересчитан.")
                .arg(qs(review->getClient()->getName())), QString::fromUtf8("Да, удалить"))) {
            return;
        }
        shop.removeReview(review, context->user());
        changed = true;
        fillList();
    }
    catch (const std::exception&) {
        showError(this, shop);
    }
}
