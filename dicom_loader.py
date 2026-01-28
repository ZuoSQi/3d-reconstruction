import SimpleITK as sitk
import sys
import os

def convert_dicom_to_nifti(dicom_dir, output_path):
    # 0. 基础检查：输入目录是否存在
    if not os.path.isdir(dicom_dir):
        print(f"Error: Input directory does not exist: {dicom_dir}")
        sys.exit(1) # 返回非0错误码，方便C++捕获

    # 确保输出文件的父目录存在 (防止因目录不存在导致保存失败)
    output_folder = os.path.dirname(output_path)
    if output_folder and not os.path.exists(output_folder):
        try:
            os.makedirs(output_folder)
        except Exception as e:
            print(f"Error: Could not create output directory: {e}")
            sys.exit(1)

    reader = sitk.ImageSeriesReader()

    # 1. 获取文件夹里所有的序列 ID
    try:
        # 这一步有时会因为文件名编码问题报错，加个try保险
        series_ids = reader.GetGDCMSeriesIDs(dicom_dir)
    except Exception as e:
        print(f"Error reading directory: {e}")
        sys.exit(1)

    if not series_ids:
        print("Error: No DICOM series found in directory.")
        sys.exit(1)

    print(f"Found {len(series_ids)} series in directory.")

    # 2. 智能筛选：找到包含文件数量最多的那个序列
    max_files = 0
    best_series_id = None

    for sid in series_ids:
        try:
            file_names = reader.GetGDCMSeriesFileNames(dicom_dir, sid)
            count = len(file_names)
            print(f" - Series ID: {sid}, Count: {count}")

            # 只要文件数更多，就更新最佳目标
            if count > max_files:
                max_files = count
                best_series_id = sid
        except Exception:
            continue

    if best_series_id is None:
        print("Error: Could not identify a valid series.")
        sys.exit(1)

    print(f"Selected Best Series: {best_series_id} (Slice Count: {max_files})")

    # 3. 读取选中的最佳序列
    dicom_names = reader.GetGDCMSeriesFileNames(dicom_dir, best_series_id)
    reader.SetFileNames(dicom_names)

    try:
        image = reader.Execute()

        # 4. 保存为 NIfTI
        # use_compression=True 可以生成 .nii.gz，文件更小，读写更快
        sitk.WriteImage(image, output_path, useCompression=True)

        print("Conversion Successful")
        # 强制刷新缓冲区，确保 C++ QProcess 能立即读到这行字
        sys.stdout.flush()

    except Exception as e:
        print(f"Error during SimpleITK conversion: {e}")
        sys.exit(1)

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: python dicom_loader.py <input_dir> <output_file>")
    else:
        convert_dicom_to_nifti(sys.argv[1], sys.argv[2])
