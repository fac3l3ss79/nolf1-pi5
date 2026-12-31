#!/usr/bin/env python3
"""Measure aligned Windows/Pi captures; never modify images or game settings."""
import argparse
import math
from PIL import Image, ImageStat


def region_spec(spec):
    try:
        name, coords = spec.split(":", 1)
        x, y, w, h = map(float, coords.split(","))
        if (not name or not all(map(math.isfinite, (x, y, w, h))) or
                min(x, y) < 0 or min(w, h) <= 0 or
                x+w > 1.00000001 or y+h > 1.00000001):
            raise ValueError
        return name, (x, y, w, h)
    except ValueError:
        raise argparse.ArgumentTypeError("expected name:x,y,width,height, all normalized to 0..1")


def metrics(image, region):
    x, y, w, h = region
    W, H = image.size
    crop = image.crop((round(x*W), round(y*H), round((x+w)*W), round((y+h)*H)))
    if not crop.width or not crop.height:
        raise ValueError("region is smaller than one pixel")
    rgb = ImageStat.Stat(crop).mean
    luma = crop.convert("L", (0.2126, 0.7152, 0.0722, 0))
    hist = luma.histogram()
    n = crop.width * crop.height

    def percentile(p):
        total = 0
        for v, count in enumerate(hist):
            total += count
            if total >= p*n:
                return v
        return 255

    sat = ImageStat.Stat(crop.convert("HSV").getchannel("S")).mean[0]/255
    return rgb, ImageStat.Stat(luma).mean[0], percentile(.1), percentile(.9), sat, (
        sum(hist[:6])/n*100), sum(hist[250:])/n*100


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("windows", help="original Windows capture")
    parser.add_argument("pi", help="Pi capture, same view and lighting state")
    parser.add_argument("--region", type=region_spec, action="append", required=True,
                        help="name:x,y,width,height in normalized screenshot coordinates; repeat for each ROI")
    args = parser.parse_args()
    with Image.open(args.windows) as ref, Image.open(args.pi) as test:
        ref, test = ref.convert("RGB"), test.convert("RGB")
        aspect_ref = ref.width/ref.height
        aspect_test = test.width/test.height
        if abs(aspect_ref/aspect_test-1) > .005:
            parser.error("aspect ratios differ; crop matched frames to the same viewport first")
        print("Display-referred RGB/luma (0..255); HSV S (0..1); dark/bright are luma <=5/>=250.")
        print("Regions must show the same content; this cannot infer a renderer gamma curve.")
        for name, roi in args.region:
            print("\n" + name)
            try:
                a, b = metrics(ref, roi), metrics(test, roi)
            except ValueError as exc:
                parser.error(str(exc))
            for label, m in (("Windows", a), ("Pi", b)):
                print(f"{label:8s} RGB {' '.join(f'{v:6.1f}' for v in m[0])}  "
                      f"Y {m[1]:6.1f} (p10 {m[2]:3d}, p90 {m[3]:3d})  "
                      f"S {m[4]:.3f}  dark {m[5]:5.1f}%  bright {m[6]:5.1f}%")
            print(f"Pi - Windows: Y {b[1]-a[1]:+.1f}, S {b[4]-a[4]:+.3f}")
    print("\nNo settings changed. Compare multiple regions/levels before adjusting anything.")


if __name__ == "__main__":
    main()
