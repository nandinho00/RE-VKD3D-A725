import tempfile
import unittest
import zipfile
from pathlib import Path

from check_log import IB, VB, open_log, summarize


def ia(thread, msg, time="1.005"):
    return f"{time}:00e0:{thread}:warn:vkd3d-proton{msg}\n"


class CheckLogTest(unittest.TestCase):
    def test_interleaved_groups_and_trailing_group(self):
        report = summarize([
            ia("01", IB), ia("01", VB), ia("02", IB), ia("02", VB),
            ia("02", VB), ia("01", VB), ia("02", IB), ia("03", VB),
            ia("01", VB), IB, VB, ia("09", ":other: Invalid VA lookup."),
        ])
        self.assertEqual(report["thread_filtered_vertices_after_each_index"],
                         {0: 1, 2: 1, 3: 1})
        self.assertEqual(report["ia_recording_warnings"], {
            "index": 4, "vertex": 7, "unattributed": 2, "vertex_before_index_on_thread": 1,
        })
        self.assertEqual(report["threads_with_index_warnings"], 2)

    def test_recording_is_not_creation_or_presumed_execution(self):
        shader = "a" * 16
        report = summarize([
            f"UMAX02.1 pair={shader} validation=pass db=1.\n",
            f"UMAX02.1 recorded={shader} indirect=1 phases=2.\n",
            f"UMAX02.1 recorded={shader} indirect=0 phases=1.\n",
            f"Attempting to use Int64Atomic operations in shader {shader}, but this is not supported.\n",
            "NX02v1 submit=12 queue=private hash=b677d48c0873c782 skip=1 fallback=0\n",
            "vkQueueSubmit returned VK_ERROR_DEVICE_LOST\n",
        ])
        self.assertEqual(report["umax_validated_pipeline_pairs"], {shader: 1})
        self.assertEqual(report["umax_two_phase_recordings_sampled_by_hash_indirect"],
                         {f"{shader}/1": 1})
        self.assertEqual(report["int64atomic_validation_rejections"], {shader: 1})
        self.assertEqual(report["nx02_hash_skip_observations_sampled"], {"b677d48c0873c782/1": 1})
        self.assertEqual(report["textual_device_loss_signals"], 1)

    def test_no_retirement_inferred_from_recording(self):
        lines=["CULL01 recorded hash=b677d48c0873c782 workers=8 batches=32 total=256."]
        a=summarize(lines)
        self.assertEqual(a["cull01_batched_recordings_sampled_workers_batches"], {"8/32":1})
        self.assertFalse(a["cull01_retired_submissions_sampled_by_hash_indirect"])
        lines.append("CULL01 retired submission hash=07e43d096e42a457 indirect=1.")
        self.assertEqual(summarize(lines)["cull01_retired_submissions_sampled_by_hash_indirect"],
                         {"07e43d096e42a457/1":1})

    def test_zip_input_and_ambiguous_zip(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "fixture.zip"
            with zipfile.ZipFile(path, "w") as archive:
                archive.writestr("fixture.txt", ia("02", VB))
            with open_log(path) as lines:
                self.assertEqual(summarize(lines)["ia_recording_warnings"]["vertex"], 1)
            with zipfile.ZipFile(path, "a") as archive:
                archive.writestr("second.log", ia("02", VB))
            with self.assertRaises(ValueError), open_log(path):
                pass


if __name__ == "__main__":
    unittest.main()
