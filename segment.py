# segment.py
import os
import numpy as np
import SimpleITK as sitk
from pathlib import Path

class ToothSegmenter:
    def __init__(self, model_folder):
        self.model_folder = model_folder
        self.predictor = None

    def load_model(self, use_gpu=True):
        try:
            from nnunetv2.inference.predict_from_raw_data import nnUNetPredictor
            import torch

            device = torch.device('cuda' if use_gpu and torch.cuda.is_available() else 'cpu')

            self.predictor = nnUNetPredictor(
                tile_step_size=0.5,
                use_gaussian=True,
                use_mirroring=False,
                perform_everything_on_device=True,
                device=device,
                verbose=False,
                verbose_preprocessing=False,
                allow_tqdm=True
            )

            self.predictor.initialize_from_trained_model_folder(
                self.model_folder,
                use_folds=(0,),
                checkpoint_name='checkpoint_final.pth'
            )

            print(f"Model loaded on {device}")
            return True

        except Exception as e:
            print(f"Model loading failed: {e}")
            return False

    def segment(self, input_nifti, output_nifti):
        try:
            output_dir = os.path.dirname(output_nifti)
            if output_dir:
                os.makedirs(output_dir, exist_ok=True)

            image = sitk.ReadImage(input_nifti)
            array = sitk.GetArrayFromImage(image)

            print(f"Input: {array.shape}, range: [{array.min()}, {array.max()}]")

            print("Predicting...")
            input_data = array[None, ...]
            properties = {
                'spacing': image.GetSpacing()[::-1],
                'origin': image.GetOrigin(),
                'direction': image.GetDirection(),
            }

            result = self.predictor.predict_single_npy_array(
                input_data, properties, None, None, save_or_return_probabilities=False
            )

            print(f"Result: {result.shape}, labels: {np.unique(result)}")

            output_image = sitk.GetImageFromArray(result)
            output_image.CopyInformation(image)
            sitk.WriteImage(output_image, output_nifti)

            print(f"Saved: {output_nifti}")
            return output_nifti

        except Exception as e:
            print(f"Segmentation failed: {e}")
            import traceback
            traceback.print_exc()
            return None

    def segment_dicom(self, dicom_folder, output_nifti):
        try:
            output_dir = os.path.dirname(output_nifti)
            if output_dir:
                os.makedirs(output_dir, exist_ok=True)

            reader = sitk.ImageSeriesReader()
            dicom_files = reader.GetGDCMSeriesFileNames(dicom_folder)

            if not dicom_files:
                print(f"No DICOM files in {dicom_folder}")
                return None

            reader.SetFileNames(dicom_files)
            image = reader.Execute()

            print(f"DICOM: {len(dicom_files)} slices, {image.GetSize()}")

            array = sitk.GetArrayFromImage(image)
            print(f"Input: {array.shape}, range: [{array.min()}, {array.max()}]")

            print("Predicting...")
            input_data = array[None, ...]
            properties = {
                'spacing': image.GetSpacing()[::-1],
                'origin': image.GetOrigin(),
                'direction': image.GetDirection(),
            }

            result = self.predictor.predict_single_npy_array(
                input_data, properties, None, None, save_or_return_probabilities=False
            )

            print(f"Result: {result.shape}, labels: {np.unique(result)}")

            output_image = sitk.GetImageFromArray(result)
            output_image.CopyInformation(image)
            sitk.WriteImage(output_image, output_nifti)

            print(f"Saved: {output_nifti}")
            return output_nifti

        except Exception as e:
            print(f"DICOM segmentation failed: {e}")
            import traceback
            traceback.print_exc()
            return None


def convert_to_vti(nifti_file, vti_file):
    try:
        import vtk
        from vtk.util import numpy_support
        import SimpleITK as sitk
        import numpy as np

        # 读取 nii
        image = sitk.ReadImage(nifti_file)
        array = sitk.GetArrayFromImage(image)   # (Z,Y,X)

        # VTK 需要 (X,Y,Z)
        dims = array.shape
        vtk_dims = (dims[2], dims[1], dims[0])

        spacing = image.GetSpacing()            # (x,y,z)
        origin = image.GetOrigin()

        # 创建 VTK image
        vtk_image = vtk.vtkImageData()
        vtk_image.SetDimensions(*vtk_dims)
        vtk_image.SetSpacing(*spacing)
        vtk_image.SetOrigin(*origin)

        # 分配 scalar（使用 unsigned short）
        vtk_image.AllocateScalars(vtk.VTK_UNSIGNED_SHORT, 1)

        # 将 numpy 写入 VTK（注意转置）
        vtk_array = numpy_support.numpy_to_vtk(
            num_array=array.transpose(2, 1, 0).ravel(order='F'),
            deep=True,
            array_type=vtk.VTK_UNSIGNED_SHORT
        )

        vtk_image.GetPointData().SetScalars(vtk_array)

        # 写文件
        writer = vtk.vtkXMLImageDataWriter()
        writer.SetFileName(vti_file)
        writer.SetInputData(vtk_image)
        writer.Write()

        print(f"[OK] VTI saved: {vti_file}")
        return True

    except Exception as e:
        print(f"[ERROR] VTI conversion failed: {e}")
        import traceback
        traceback.print_exc()
        return False


if __name__ == "__main__":
    import sys

    MODEL = r'C:\Users\zuoshuqi\nnUNet_data\nnUNet_results\Dataset111_DentalCT\nnUNetTrainer__nnUNetPlans__3d_fullres'

    if len(sys.argv) >= 3:
        input_path = sys.argv[1]
        output_file = sys.argv[2]

        segmenter = ToothSegmenter(MODEL)
        if segmenter.load_model():
            if os.path.isdir(input_path):
                result = segmenter.segment_dicom(input_path, output_file)
            else:
                result = segmenter.segment(input_path, output_file)

            if result:
                vti_file = output_file.replace('.nii.gz', '.vti')
                convert_to_vti(result, vti_file)
    else:
        INPUT = r'E:\Code\01HandleDemo\3DReconstruction\test_data\PreDentalSurgery.nii.gz'
        OUTPUT = r'E:\Code\01HandleDemo\3DReconstruction\test_output\result.nii.gz'

        segmenter = ToothSegmenter(MODEL)
        if segmenter.load_model():
            result = segmenter.segment(INPUT, OUTPUT)
            if result:
                vti_file = OUTPUT.replace('.nii.gz', '.vti')
                convert_to_vti(result, vti_file)
