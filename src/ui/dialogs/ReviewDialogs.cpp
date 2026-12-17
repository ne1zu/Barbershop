#include "ui/dialogs/ReviewDialogs.h"
#include "ui/app/QtOwnership.h"
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QGraphicsDropShadowEffect>
#include <QPlainTextEdit>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include "ui/utils/UiUtils.h"
#include "common/config.h"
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

StarRow::StarRow(QWidget* parent) : QWidget(parent) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    for (int i = 0; i < MAX_REVIEW_RATING; ++i) {
        QPushButton* star = makeQt<QPushButton>(QString::fromUtf8("★"));
        star->setObjectName("starButton");
        star->setCursor(Qt::PointingHandCursor);
        star->setFocusPolicy(Qt::NoFocus);
        star->setProperty("lit", false);
        star->installEventFilter(this);
        connect(star, &QPushButton::clicked, this, [this, i]() {
            setRating(i + 1);
            emit picked(i + 1);
        });
        buttons[static_cast<std::size_t>(i)] = star;
        layout->addWidget(star);
    }
}

void StarRow::paint(int upTo) {
    for (int i = 0; i < MAX_REVIEW_RATING; ++i) {
        QPushButton* star = buttons[static_cast<std::size_t>(i)];
        star->setProperty("lit", i < upTo);
        repolish(star);
    }
}

bool StarRow::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::Enter || event->type() == QEvent::Leave) {
        for (int i = 0; i < MAX_REVIEW_RATING; ++i) {
            if (watched != buttons[static_cast<std::size_t>(i)]) continue;
            paint(event->type() == QEvent::Enter ? i + 1 : current);
        }
    }
    return QWidget::eventFilter(watched, event);
}

void StarRow::setRating(int value) {
    current = value;
    paint(current);
}

int StarRow::rating() const { return current; }

ReviewDialog::ReviewDialog(AppContext* contextValue, const std::shared_ptr<Appointment>& appointmentValue,
    QWidget* parent, int initialRating)
    : QDialog(parent), context(contextValue), appointment(appointmentValue), stars(makeQt<StarRow>()),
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

    connect(stars, &StarRow::picked, this, &ReviewDialog::setRating);
    root->addWidget(stars, 0, Qt::AlignLeft);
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
    if (initialRating >= MIN_REVIEW_RATING && initialRating <= MAX_REVIEW_RATING) setRating(initialRating);
}

void ReviewDialog::setRating(int value) {
    rating = value;
    stars->setRating(value);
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
    catch (const BarbershopException&) {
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
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}

ReviewPrompt::ReviewPrompt(AppContext* contextValue, QWidget* parent)
    : QFrame(parent), context(contextValue), infoLabel(makeLabel(QString(), "muted")),
    moreLabel(makeLabel(QString(), "mutedSmall")), animation(makeQt<QPropertyAnimation>(this, "pos", this)) {
    setObjectName("reviewPrompt");
    setFixedWidth(440);
    auto* shadow = makeQt<QGraphicsDropShadowEffect>(this);
    shadow->setBlurRadius(36);
    shadow->setOffset(0, 8);
    shadow->setColor(QColor(0, 0, 0, 170));
    setGraphicsEffect(shadow);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(18, 14, 14, 14);
    layout->setSpacing(14);
    layout->addWidget(makeLabel(QString::fromUtf8("★"), "starsLarge"), 0, Qt::AlignTop);
    auto* texts = makeQt<QVBoxLayout>();
    texts->setSpacing(3);
    texts->addWidget(makeLabel(QString::fromUtf8("Как прошёл визит?"), "infoValue"));
    infoLabel->setWordWrap(true);
    texts->addWidget(infoLabel);
    moreLabel->setWordWrap(true);
    texts->addWidget(moreLabel);
    layout->addLayout(texts, 1);
    QPushButton* rate = makeButton(QString::fromUtf8("Оценить"), "primary");
    rate->setStyleSheet("padding: 7px 18px;");
    QPushButton* close = makeButton(QString::fromUtf8("✕"), "ghost");
    close->setStyleSheet("padding: 6px 0px;");
    close->setFixedWidth(34);
    close->setToolTip(QString::fromUtf8("Закрыть до следующего входа"));
    layout->addWidget(rate, 0, Qt::AlignVCenter);
    layout->addWidget(close, 0, Qt::AlignVCenter);
    connect(rate, &QPushButton::clicked, this, &ReviewPrompt::onRate);
    connect(close, &QPushButton::clicked, this, &ReviewPrompt::onDismiss);
    animation->setDuration(380);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    hide();
}

QPoint ReviewPrompt::restingPosition() const {
    const QWidget* host = parentWidget();
    return QPoint(host->width() - width() - 24, host->height() - height() - 24);
}

void ReviewPrompt::place() {
    if (!isVisible()) return;
    adjustSize();
    if (animation->state() == QAbstractAnimation::Running) animation->stop();
    move(restingPosition());
}

void ReviewPrompt::refresh() {
    target = nullptr;
    const std::shared_ptr<Client> me = context->client();
    std::vector<std::shared_ptr<Appointment>> waiting;
    if (me) {
        for (const auto& visit : unreviewedVisits(context->shop(), *me)) {
            if (!dismissed.contains(visit->getId())) waiting.push_back(visit);
        }
    }
    if (waiting.empty()) {
        setVisible(false);
        return;
    }
    target = waiting.front();
    infoLabel->setText(QString::fromUtf8("%1 · %2 · %3")
        .arg(qs(target->getService()->getName()), qs(target->getMaster()->getName()), formatDayTime(target->getStart())));
    moreLabel->setVisible(waiting.size() > 1);
    moreLabel->setText(QString::fromUtf8("Ещё визитов без оценки: %1").arg(waiting.size() - 1));
    const bool wasHidden = !isVisible();
    adjustSize();
    if (!wasHidden) return;
    show();
    raise();
    const QPoint end = restingPosition();
    animation->stop();
    animation->setStartValue(QPoint(end.x(), parentWidget()->height() + 10));
    animation->setEndValue(end);
    animation->start();
}

void ReviewPrompt::onRate() {
    if (!target) return;
    ReviewDialog dialog(context, target, parentWidget());
    if (dialog.exec() == QDialog::Accepted) {
        setVisible(false);
        emit reviewed();
    }
}

void ReviewPrompt::onDismiss() {
    if (const std::shared_ptr<Client> me = context->client(); me) {
        for (const auto& visit : unreviewedVisits(context->shop(), *me)) dismissed.insert(visit->getId());
    }
    setVisible(false);
}
