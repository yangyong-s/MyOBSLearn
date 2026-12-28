import AVFoundation
import Foundation

// 逐个解码第一帧，避免只凭文件扩展名判断录制成功。
let directory = URL(fileURLWithPath: CommandLine.arguments[1])
let movies = try FileManager.default.contentsOfDirectory(at: directory, includingPropertiesForKeys: nil)
    .filter { $0.pathExtension == "mp4" }
guard movies.count == 4 else { fatalError("需要四次录制，当前为 \(movies.count)") }
for url in movies.sorted(by: { $0.path < $1.path }) {
    let asset = AVURLAsset(url: url)
    let name = url.lastPathComponent
    let small = name.contains("360p")
    guard let video = try await asset.loadTracks(withMediaType: .video).first,
          let audio = try await asset.loadTracks(withMediaType: .audio).first else {
        fatalError("缺少音轨或画面")
    }
    let size = try await video.load(.naturalSize)
    let fps = try await video.load(.nominalFrameRate)
    let duration = try await asset.load(.duration).seconds
    let image = try await AVAssetImageGenerator(asset: asset).image(at: CMTime(seconds: 1, preferredTimescale: 600)).image
    let sound = try await audio.load(.timeRange).duration.seconds
    print(name, size, fps, duration, sound, image.width)
    guard size == (small ? CGSize(width:640, height:360) : CGSize(width:1280, height:720)),
          abs(fps - (small ? 15 : 30)) < 1,
          duration > (name.hasPrefix("L21") ? 1 : 4), sound > 1 else {
        fatalError("输出参数不符合预期")
    }
}
