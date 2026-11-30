#pragma once
#include "../application/HomeUrlInput.h"
#include <QDialog>
#include <QCheckBox>
#include <QRadioButton>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <optional>

// Counts only: this window never receives or stores links or credentials.
class BatchInputConfirmation final : public QDialog
{
public:
    BatchInputConfirmation(qsizetype count, qsizetype ignored, QWidget* parent = nullptr, qsizetype exact = 0,
        bool offerImportedCookie = false, bool offerFirefox = false, std::optional<int> playlistLimit = std::nullopt,
        bool publicBatchTest = false, bool sharedOutput = false, bool homeTrial = false, bool stagedPublish = false,
        bool existingTarget = false, bool optionalTrial = false, bool regularTemporaryOutput = false,
        bool fieldTrial = false) : QDialog(parent)
    {
        setWindowTitle(QStringLiteral("确认批量下载"));
        setMinimumWidth(480);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(20, 20, 20, 20);
        layout->setSpacing(16);
        // Negative ignored means the inputs are already staged: original rejected tokens are not part of this snapshot.
        auto* summary = new QLabel(ignored < 0
            ? QStringLiteral("本次待执行链接：%1；未联网检查可下载性。首页未通过前缀筛选的片段未加入暂存。").arg(count)
            : homeUrlInputSummary(count, ignored), this);
        summary->setTextFormat(Qt::PlainText); summary->setWordWrap(true);
        layout->addWidget(summary);
        auto* counts = new QLabel(QStringLiteral("精确快照：%1；自动规则：%2").arg(exact).arg(count - exact), this);
        counts->setTextFormat(Qt::PlainText); counts->setWordWrap(true);
        layout->addWidget(counts);
        auto* explanation = new QLabel(fieldTrial ? QStringLiteral("仅在明确授权后匿名联网，处理一条公开链接的前两项；不读取登录信息。取消可返回，待执行项保留。") : exact > 0
            ? QStringLiteral("精确快照：%1；自动规则：%2。\n精确项使用添加时冻结的格式及参数，自动项逐项读取当前设置；执行时仍使用现有登录来源。\n取消可返回修改；未勾选项继续保留。").arg(exact).arg(count - exact)
            : QStringLiteral("确认本次待执行链接；如需修改，请取消后清空待执行并重新添加。\n"
                "确认后按输入顺序执行自动项，不使用之前解析的精确Format ID。\n"
                "沿用当前下载设置与现有登录来源；隐藏高级选项仍生效。"), this);
        explanation->setTextFormat(Qt::PlainText); explanation->setWordWrap(true);
        layout->addWidget(explanation);
        if (playlistLimit && count > exact)
        {
            auto* scope = new QLabel(((*playlistLimit > 0)
                ? QStringLiteral("播放列表／频道已开启：每个自动链接最多处理 %1 项。").arg(*playlistLimit)
                : QStringLiteral("播放列表／频道已开启：每个自动链接不限制列表项数。")) +
                QStringLiteral("\n列表由 yt-dlp 处理，不展开成独立任务；批次成功和失败按输入链接计数，不是视频数。"), this);
            scope->setObjectName(QStringLiteral("batchPlaylistScope"));
            scope->setTextFormat(Qt::PlainText);
            scope->setWordWrap(true);
            layout->addWidget(scope);
        }
        if ((homeTrial || optionalTrial) && !publicBatchTest && !offerImportedCookie && !offerFirefox && exact == 0 && count > 0 && playlistLimit)
        {
            m_homeTrialCheck = new QCheckBox(QStringLiteral("本批启用逐条目选流试用（匿名联网）"), this);
            m_homeTrialCheck->setObjectName(QStringLiteral("r08HomeTrialConsent"));
            layout->addWidget(m_homeTrialCheck);
            const auto scope = fieldTrial ? QStringLiteral("未勾选不会启动，不会回退原路径。试用只写启动器指定的专用输出。") : regularTemporaryOutput ? QStringLiteral("不勾选仍走原下载路径；勾选后只写系统临时位置中的本批专用目录，不更改保存设置。请及时另存成品，系统可能清理临时目录。") :
                optionalTrial ? QStringLiteral("不勾选仍走原下载路径；勾选后只写本批新建的隔离暂存和成品目录。") : existingTarget ? QStringLiteral("默认不启用。只使用启动器创建的隔离试用目录，不更改日常保存位置。") :
                QStringLiteral("默认不启用。勾选后只写入本批新建的专用目录，不更改日常保存位置。");
            auto* hint = new QLabel(scope + QStringLiteral(
                "优先选择画质上限内的纯视频，必要时保留合一流的原音轨。条目失败只停止当前链接；停止本批会保留文件，不续传。") +
                (existingTarget ? QStringLiteral("\n每条链接先写入本批暂存目录；成品保存到试用父目录的 existing，同名文件不覆盖，暂存副本保留。主动取消后不再自动保存。") :
                 stagedPublish ? QStringLiteral("\n每条链接先写入独立暂存目录；已核实的成品保存到 final。同名目标不覆盖，暂存副本保留。主动取消后不再自动保存。") : QString{}), this);
            hint->setWordWrap(true);
            layout->addWidget(hint);
        }
        if (publicBatchTest)
        {
            m_publicTestCheck = new QCheckBox(QStringLiteral("我同意本批匿名联网并按上述范围下载"), this);
            layout->addWidget(m_publicTestCheck);
            auto* hint = new QLabel(QStringLiteral("仅写入本次启动器指定的独立目录，不读取浏览器或已保存 Cookie。"
                "优先选择画质上限内的纯视频；无合格纯视频时，可选择上限内的合一流并保留原音轨。"
                "单视频按一项处理；选择「全部」时请先确认列表规模。"
                "条目失败会停止当前列表，已写文件保留，批次继续下一条链接。"), this);
            hint->setWordWrap(true);
            layout->addWidget(hint);
            if (sharedOutput)
            {
                auto* existing = new QLabel(QStringLiteral("本批共用测试保存目录；已有同名成品保留且不算新下载。若发现当前视频可能关联的未完成文件，将保留原样并停止当前链接，不尝试续传。"), this);
                existing->setWordWrap(true);
                layout->addWidget(existing);
            }
        }
        if (offerImportedCookie && count > 0 && exact == 0 && !publicBatchTest && !homeTrial)
        {
            explanation->setText(QStringLiteral("确认后按输入顺序逐链接选流并下载，沿用当前下载设置。请选择本批登录方式。"));
            m_anonymousRadio = new QRadioButton(QStringLiteral("本批匿名下载"), this);
            m_importedRadio = new QRadioButton(QStringLiteral("本批使用已导入 Cookie 解析并下载"), this);
            m_anonymousRadio->setObjectName(QStringLiteral("batchAnonymous"));
            m_importedRadio->setObjectName(QStringLiteral("batchImportedCookie"));
            m_anonymousRadio->setChecked(true);
            layout->addWidget(m_anonymousRadio);
            layout->addWidget(m_importedRadio);
            auto* hint = new QLabel(QStringLiteral("匿名选流和下载均不使用已导入 Cookie 或浏览器登录。使用已导入 Cookie 仅限 HTTPS 单视频。选择只对本批有效。"), this);
            hint->setTextFormat(Qt::PlainText);
            hint->setWordWrap(true);
            layout->addWidget(hint);
        }
        else if ((offerImportedCookie || offerFirefox) && count > exact && !publicBatchTest)
        {
            m_loginCheck = new QCheckBox(offerImportedCookie
                ? QStringLiteral("本批自动项使用已导入 Cookie 解析并下载")
                : QStringLiteral("本批自动项使用 Firefox 登录解析并下载"), this);
            m_offersImported = offerImportedCookie;
            layout->addWidget(m_loginCheck);
            auto* hint = new QLabel(offerImportedCookie
                ? QStringLiteral("仅限 HTTPS 单视频自动项。解析与下载共用同一份任务临时 Cookie，不读取浏览器；未勾选不会启动本批。")
                : QStringLiteral("仅限 HTTPS 单视频自动项。选流与下载在同一次运行中使用 Firefox 登录，不导出 Cookie；未勾选不会启动本批。"), this);
            hint->setTextFormat(Qt::PlainText);
            hint->setWordWrap(true);
            layout->addWidget(hint);
        }
        auto* row = new QHBoxLayout;
        row->addStretch();
        cancelButton = new QPushButton(QStringLiteral("取消"), this);
        startButton = new QPushButton(QStringLiteral("开始下载"), this);
        cancelButton->setDefault(true);
        startButton->setAutoDefault(false);
        startButton->setEnabled(count > 0 && !m_loginCheck && !m_publicTestCheck && !homeTrial);
        if (m_homeTrialCheck && homeTrial) connect(m_homeTrialCheck, &QCheckBox::toggled, startButton, &QPushButton::setEnabled);
        if (m_loginCheck) connect(m_loginCheck, &QCheckBox::toggled, startButton, &QPushButton::setEnabled);
        if (m_publicTestCheck) connect(m_publicTestCheck, &QCheckBox::toggled, this, [this, count, exact](bool checked) {
            startButton->setEnabled(checked && count > 0 && exact == 0);
        });
        row->addWidget(cancelButton); row->addWidget(startButton);
        layout->addLayout(row);
        connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
        connect(startButton, &QPushButton::clicked, this, &QDialog::accept);
    }
    bool useHomeTrial() const { return result() == Accepted && m_homeTrialCheck && m_homeTrialCheck->isChecked(); }
    bool usePublicBatchTest() const { return result() == Accepted && m_publicTestCheck && m_publicTestCheck->isChecked(); }
    bool useAnonymous() const { return result() == Accepted && m_anonymousRadio && m_anonymousRadio->isChecked(); }
    bool useImportedCookie() const
    {
        return m_importedRadio ? result() == Accepted && m_importedRadio->isChecked()
                               : m_offersImported && loginAuthorized();
    }
    bool useFirefox() const { return !m_offersImported && loginAuthorized(); }
    QPushButton* cancelButton = nullptr;
    QPushButton* startButton = nullptr;
private:
    bool loginAuthorized() const { return result() == Accepted && m_loginCheck && m_loginCheck->isChecked(); }
    QCheckBox* m_publicTestCheck = nullptr;
    QCheckBox* m_homeTrialCheck = nullptr;
    QCheckBox* m_loginCheck = nullptr;
    QRadioButton* m_anonymousRadio = nullptr;
    QRadioButton* m_importedRadio = nullptr;
    bool m_offersImported = false;
};
