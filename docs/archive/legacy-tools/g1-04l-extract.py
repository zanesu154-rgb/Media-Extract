from pathlib import Path
p=Path('YtdlpGuiRelease_2.0.cpp')
s=p.read_text(encoding='utf-8-sig')
a=s.index('void YtdlpGuiRelease_2_0::startSelectedDownload()')
b=s.index('    const auto request = YtDlpAdapter::captureDownloadRequest(options);',a)
prepare=s[a:b].replace('void YtdlpGuiRelease_2_0::startSelectedDownload()', 'bool YtdlpGuiRelease_2_0::prepareSelectedOptions(DownloadOptions& options)').replace('return;', 'return false;').replace('    DownloadOptions options = readCommonDownloadOptions();','    options = readCommonDownloadOptions();')
extra='''    return true;
}

void YtdlpGuiRelease_2_0::addSelectedToPending()
{
    if (m_playlistCheck && m_playlistCheck->isChecked())
    {
        QMessageBox::information(this, "精确格式仅限单视频", "请关闭播放列表后再添加精确格式，避免把本视频ID用于其他视频。");
        return;
    }
    DownloadOptions options;
    if (!prepareSelectedOptions(options)) return;
    const auto request = YtDlpAdapter::captureDownloadRequest(options);
    if (!request || !m_pendingBatchPanel->appendExact(*request))
        QMessageBox::warning(this, "未添加精确项目", "当前请求无法暂存，已有项目保持不变。");
}

void YtdlpGuiRelease_2_0::startSelectedDownload()
{
    DownloadOptions options;
    if (!prepareSelectedOptions(options)) return;
'''
s=s[:a]+prepare+extra+s[b:]
p.write_text(s,encoding='utf-8')
