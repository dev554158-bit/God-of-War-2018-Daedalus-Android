package ro.cobrabm.fexdroid;

import android.graphics.*;

/** Neutral controller symbols. The key names match the existing touch layout. */
final class PadSymbols {
    static Bitmap make(String key) {
        Bitmap image=Bitmap.createBitmap(192,192,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(image);
        Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setColor(0xc214211b);
        c.drawCircle(96,96,89,p);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(5);
        p.setColor(0xffd8e5cf);
        c.drawCircle(96,96,89,p);
        if(key.equals("dpad")) {
            p.setStrokeWidth(26);
            c.drawLine(96,30,96,162,p);
            c.drawLine(30,96,162,96,p);
        } else if(key.endsWith("stick")) {
            p.setStyle(Paint.Style.FILL);
            p.setColor(0x708aaa91);
            c.drawCircle(96,96,53,p);
        } else {
            String label;
            switch(key) {
                case "circle": label="○"; break;
                case "square": label="□"; break;
                case "triangle": label="△"; break;
                case "cross": label="×"; break;
                case "touchpad": label="▭"; break;
                case "options": label="≡"; break;
                default: label=key.toUpperCase(java.util.Locale.ROOT);
            }
            p.setStyle(Paint.Style.FILL);
            p.setTextSize(label.length()>1 ? 64 : 97);
            p.setTypeface(Typeface.DEFAULT_BOLD);
            p.setTextAlign(Paint.Align.CENTER);
            c.drawText(label,96,96-(p.ascent()+p.descent())/2,p);
        }
        return image;
    }
}
