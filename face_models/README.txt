Place official OpenCV Zoo YuNet and SFace models here:
face_detection_yunet_2023mar.onnx
face_recognition_sface_2021dec.onnx
Install_Face_Tracking.cmd downloads them after user confirmation (requires internet),
or copy separately obtained official model files for an offline installation.
Model binaries are not included in this source ZIP.
Source: https://github.com/opencv/opencv_zoo
Check the upstream model-specific LICENSE files before distributing the models.

For v1.5.1 the SHA-256 pins match the user-provided installation diagnostic:
YuNet: 8F2383E4DD3CFBB4553EA8718107FC0423210DC964F9F4280604804ED2552FA4
SFace: 0BA9FBFA01B5270C96627C4EF784DA859931E02F04419C829E83484087C34E79
Build_Face_Engine.cmd verifies these offline before runtime smoke testing.
