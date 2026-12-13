#include "update_dialog.hpp"
#include "ui_update_dialog.h"
#include <scwx/qt/main/application_paths.hpp>
#include <scwx/qt/main/versions.hpp>
#include <scwx/qt/manager/download_manager.hpp>
#include <scwx/qt/manager/font_manager.hpp>
#include <scwx/qt/ui/download_dialog.hpp>
#include <scwx/util/digest.hpp>
#include <scwx/util/logger.hpp>

#include <QDesktopServices>
#include <QFontDatabase>
#include <QMessageBox>
#include <QProcess>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <string_view>
#include <vector>

#include <openssl/evp.h>

namespace scwx::qt::ui
{

static const std::string logPrefix_ = "scwx::qt::ui::update_dialog";
static const auto        logger_    = scwx::util::Logger::Create(logPrefix_);

// Verify the downloaded installer against the SHA-256 the GitHub release API
// published for that asset. Without this the application executes whatever
// bytes arrived over the connection, trusting transport security alone.
static bool VerifyInstallerDigest(const std::filesystem::path& installer,
                                  const std::string&           expectedDigest)
{
   static constexpr std::string_view kSha256Prefix {"sha256:"};

   if (expectedDigest.empty())
   {
      logger_->error(
         "Update asset has no published digest, refusing to run "
         "it: {}",
         installer.string());
      return false;
   }

   if (!expectedDigest.starts_with(kSha256Prefix))
   {
      logger_->error("Unsupported update digest algorithm: {}", expectedDigest);
      return false;
   }

   std::ifstream input {installer, std::ios::binary};
   if (!input)
   {
      logger_->error("Could not open downloaded update for verification");
      return false;
   }

   std::vector<std::uint8_t> digest {};
   if (!scwx::util::ComputeDigest(EVP_sha256(), input, digest))
   {
      logger_->error("Could not compute SHA-256 of the downloaded update");
      return false;
   }

   std::string calculated {};
   calculated.reserve(digest.size() * 2);
   static constexpr char kHex[] = "0123456789abcdef";
   for (auto byte : digest)
   {
      calculated.push_back(kHex[(byte >> 4) & 0x0F]);
      calculated.push_back(kHex[byte & 0x0F]);
   }

   std::string expected {expectedDigest.substr(kSha256Prefix.size())};
   std::transform(expected.begin(),
                  expected.end(),
                  expected.begin(),
                  [](unsigned char c) { return std::tolower(c); });

   if (calculated != expected)
   {
      logger_->error(
         "Update digest mismatch: expected {}, got {}", expected, calculated);
      return false;
   }

   return true;
}

class UpdateDialog::Impl
{
public:
   explicit Impl(UpdateDialog* self) : self_ {self} {};
   ~Impl() = default;

   void HandleAsset(const types::gh::ReleaseAsset& asset);

   UpdateDialog* self_;

   std::shared_ptr<manager::DownloadManager> downloadManager_ {
      manager::DownloadManager::Instance()};

   std::string downloadUrl_ {};
   std::string installUrl_ {};
   std::string installFilename_ {};
   std::string installDigest_ {};
};

UpdateDialog::UpdateDialog(QWidget* parent) :
    QDialog(parent), p {std::make_unique<Impl>(this)}, ui(new Ui::UpdateDialog)
{
#if !defined(__APPLE__)
   static constexpr int titleFontSize = 12;
#else
   static constexpr int titleFontSize = 16;
#endif

   ui->setupUi(this);

   const int titleFontId =
      manager::FontManager::Instance().GetFontId(types::Font::din1451alt_g);
   const QString titleFontFamily =
      QFontDatabase::applicationFontFamilies(titleFontId).at(0);
   const QFont titleFont(titleFontFamily, titleFontSize);
   ui->bannerLabel->setFont(titleFont);

   ui->releaseNotesText->setOpenExternalLinks(true);

   ui->installUpdateButton->setVisible(false);
}

UpdateDialog::~UpdateDialog()
{
   delete ui;
}

void UpdateDialog::UpdateReleaseInfo(const std::string&        latestVersion,
                                     const types::gh::Release& latestRelease)
{
   ui->versionLabel->setText(tr("Supercell Wx v%1 is now available. You are "
                                "currently running version %2.")
                                .arg(latestVersion.c_str())
                                .arg(main::kVersionString_.c_str()));

   ui->releaseNotesText->setMarkdown(
      QString::fromStdString(latestRelease.body_));

   p->downloadUrl_ = latestRelease.htmlUrl_;

   ui->installUpdateButton->setVisible(false);

   for (auto& asset : latestRelease.assets_)
   {
      p->HandleAsset(asset);
   }
}

void UpdateDialog::Impl::HandleAsset(const types::gh::ReleaseAsset& asset)
{
#if defined(_WIN32)

#   if defined(_M_AMD64)
   static const std::string assetSuffix = "-x64.msi";
#   else
   static const std::string assetSuffix = "-arm64.msi";
#   endif

   if (asset.name_.ends_with(assetSuffix))
   {
      self_->ui->installUpdateButton->setVisible(true);
      installUrl_      = asset.browserDownloadUrl_;
      installFilename_ = asset.name_;
      installDigest_   = asset.digest_;
   }
#else
   Q_UNUSED(asset)
#endif
}

void UpdateDialog::on_downloadButton_clicked()
{
   if (!p->downloadUrl_.empty())
   {
      QDesktopServices::openUrl(QUrl {QString::fromStdString(p->downloadUrl_)});
   }
}

void UpdateDialog::on_installUpdateButton_clicked()
{
   if (!p->installUrl_.empty())
   {
      ui->installUpdateButton->setEnabled(false);

      const std::filesystem::path destinationPath {
         scwx::qt::main::ApplicationPaths::GetLocation(
            scwx::qt::main::ApplicationPaths::StandardLocation::Temp)
            .generic_string()};

      const std::shared_ptr<request::DownloadRequest> request =
         std::make_shared<request::DownloadRequest>(
            p->installUrl_, destinationPath / p->installFilename_);

      DownloadDialog* downloadDialog = new DownloadDialog(this);
      downloadDialog->setAttribute(Qt::WA_DeleteOnClose);

      // Connect request signals
      connect(request.get(),
              &request::DownloadRequest::ProgressUpdated,
              downloadDialog,
              &DownloadDialog::UpdateProgress);
      connect(request.get(),
              &request::DownloadRequest::RequestComplete,
              downloadDialog,
              [=](request::DownloadRequest::CompleteReason reason)
              {
                 switch (reason)
                 {
                 case request::DownloadRequest::CompleteReason::OK:
                    downloadDialog->FinishDownload();
                    break;

                 default:
                    downloadDialog->CancelDownload();
                    break;
                 }
              });

      // Connect dialog signals
      connect(
         downloadDialog,
         &QDialog::accepted,
         this,
         [=, this]()
         {
            std::filesystem::path installerPackage =
               request->destination_path();
            installerPackage.make_preferred();

            if (!VerifyInstallerDigest(installerPackage, p->installDigest_))
            {
               // Do not execute unverified bytes. Remove the download so a
               // retry cannot silently reuse it.
               std::error_code error;
               std::filesystem::remove(installerPackage, error);

               QMessageBox::critical(
                  this,
                  tr("Update Failed"),
                  tr("The downloaded update could not be verified against the "
                     "published SHA-256 digest, so it was not run. Please "
                     "download the update manually from the release page."));

               ui->installUpdateButton->setEnabled(true);
               return;
            }

            logger_->info("Launching application installer: {}",
                          installerPackage.string());

            if (!QProcess::startDetached(
                   "msiexec.exe",
                   {"/i", QString::fromStdString(installerPackage.string())}))
            {
               logger_->error("Failed to launch installer");
            }

            ui->installUpdateButton->setEnabled(true);
         });
      connect(downloadDialog,
              &QDialog::rejected,
              this,
              [=, this]()
              {
                 request->Cancel();

                 ui->installUpdateButton->setEnabled(true);
              });

      downloadDialog->set_filename(p->installFilename_);
      downloadDialog->StartDownload();

      p->downloadManager_->Download(request);
   }
}

} // namespace scwx::qt::ui
