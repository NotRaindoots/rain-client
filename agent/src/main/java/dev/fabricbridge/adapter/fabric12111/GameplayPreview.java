package dev.fabricbridge.adapter.fabric12111;
import dev.fabricbridge.gameplay.GameAccess;
import dev.fabricbridge.ui.NativeUi;
import java.util.ArrayList;
import java.util.List;
import net.minecraft.client.MinecraftClient;
import org.joml.Quaternionf;
import org.joml.Vector3f;
import org.joml.Vector4f;

/** Projects version-neutral preview boxes into the existing native overlay. */
final class GameplayPreview {
    private GameplayPreview(){}
    static void render(MinecraftClient client,List<GameAccess.Mark> marks){
        List<Float> lines=new ArrayList<>();List<Integer> colors=new ArrayList<>();
        var camera=client.gameRenderer.getCamera();var origin=camera.getCameraPos();
        var rotation=new Quaternionf(camera.getRotation()).conjugate();
        var projection=client.gameRenderer.getBasicProjectionMatrix(client.options.getFov().getValue().floatValue());
        int width=client.getWindow().getFramebufferWidth(),height=client.getWindow().getFramebufferHeight();
        int[][] edges={{0,1},{0,2},{0,4},{1,3},{1,5},{2,3},{2,6},{3,7},{4,5},{4,6},{5,7},{6,7}};
        for(var mark:marks){
            var b=mark.box();float[][] points=new float[8][];
            for(int i=0;i<8;i++){
                Vector3f v=new Vector3f((float)(((i&1)==0?b.minX():b.maxX())-origin.x),(float)(((i&2)==0?b.minY():b.maxY())-origin.y),(float)(((i&4)==0?b.minZ():b.maxZ())-origin.z)).rotate(rotation);
                Vector4f p=projection.transform(new Vector4f(v,1));
                if(p.w>.05f)points[i]=new float[]{(p.x/p.w+1)*width/2,(1-p.y/p.w)*height/2};
            }
            for(int[] edge:edges){float[] a=points[edge[0]],b2=points[edge[1]];if(a==null || b2==null)continue;lines.add(a[0]);lines.add(a[1]);lines.add(b2[0]);lines.add(b2[1]);colors.add(mark.color());}
        }
        float[] data=new float[lines.size()];int[] ink=new int[colors.size()];for(int i=0;i<data.length;i++)data[i]=lines.get(i);for(int i=0;i<ink.length;i++)ink[i]=colors.get(i);NativeUi.preview(data,ink);
    }
}
