#pragma once

#include <QDir>
#include <QFile>
#include <QTimer>
#include <memory>
#include <rhi/qrhi.h>

namespace Post {

inline const QString &sceneTraceDirectory() {
    static const QString path=qEnvironmentVariable("QUARTZ_SCENE_TRACE");
    return path;
}

// A test requests one capture by creating a 'request' directory. Rename it
// once all resident meshes have finished uploading. The tag belongs to this
// frame, including all asynchronous readbacks submitted for it.
inline QString claimSceneTrace() {
    const auto &path=sceneTraceDirectory();
    if(path.isEmpty()) return {};
    QDir dir(path);
    if(!dir.exists("request")) return {};
    static unsigned serial=0;
    const QString name=QString::number(++serial);
    if(!dir.rename("request",name)) return {};
    return dir.filePath(name);
}

inline void readSceneTexture(QRhi *gpu,QRhiCommandBuffer *cb,QRhiTexture *texture,const QString &stem) {
    auto result=std::make_shared<QRhiReadbackResult>();
    result->completed=[result,stem] {
        QFile out(stem+".raw");
        if(out.open(QIODevice::WriteOnly) && out.write(result->data)==result->data.size() && out.flush())
            qInfo()<<"Scene readback"<<stem<<result->pixelSize<<result->format<<result->data.size();
        // The callback and QRhi may still be using this result.
        QTimer::singleShot(0,[result]{result->completed={};});
    };
    auto updates=gpu->nextResourceUpdateBatch();
    updates->readBackTexture(QRhiReadbackDescription(texture),result.get());
    cb->resourceUpdate(updates);
}

} // namespace Post
