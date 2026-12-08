// SPDX-License-Identifier: GPL-3.0-or-later
package dev.nxnative.android;
import java.util.Objects;
public final class KodamaGraphicsPolicyTest {
    public static void main(String[] args) {
        int checks=0;
        for (String req : new String[]{null,"","1920x1080","1280x720","original"})
        for (String def : new String[]{null,"1920x1080","1280x720","1600x900"})
        for (int flags=0;flags<16;flags++) {
            boolean auto=(flags&1)!=0, first=(flags&2)!=0, own=(flags&4)!=0, simple=(flags&8)!=0;
            String expected;
            if (req==null||req.isEmpty()) expected=null;
            else if (auto&&first&&own) expected=null;
            else if (auto&&first&&req.equals("1920x1080")) expected=simple&&"1920x1080".equals(def)?"1280x720":null;
            else expected=req;
            String got=KodamaGraphicsPolicy.windowToWrite(req,auto,first,own,simple,def);
            if (!Objects.equals(expected,got)) throw new AssertionError("case "+checks+": "+got+" != "+expected);
            checks++;
        }
        System.out.println(checks+" graphics recommendation cases passed");
    }
}
